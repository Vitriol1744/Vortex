/*
 * Created by v1tr10l7 on 11.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Core.hpp>
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Core/Math/Quaternion.hpp>
#include <Vortex/Reflection/Export.hpp>
#include <Vortex/Serialization/Archive.hpp>

#include <variant>

import Prism.Containers.Span;
import Prism.Memory.Memory;
import Prism.Ranges.Access;
import Vortex.Reflection.Reflection;

namespace Vortex
{
    using Prism::DecayType;
    namespace
    {
        // Leaked on purpose: may be read during static destruction.
        Vector<FunctionInfo>& FunctionList()
        {
            static auto* functions = new Vector<FunctionInfo>();
            return *functions;
        }
        Vector<StructInfo>& StructList()
        {
            static auto* structs = new Vector<StructInfo>();
            return *structs;
        }
        u64   s_Generation         = 0;
        usize s_RegistrationErrors = 0;

        constexpr const char* kKindNames[] = {
            "None",    "bool",    "int",        "uint", "ulong",   "long",  "float", "double",
            "Vector2", "Vector3", "Vector4",    "Quaternion", "string", "Actor", "Asset",
            "struct",
        };
        static_assert(Prism::Size(kKindNames) == static_cast<usize>(ValueKind::eCount));

        constexpr const char* kAxes[] = {"x", "y", "z", "w"};

        template <typename V>
        void WriteComponents(ArchiveWriter& writer, const V& v, usize count)
        {
            for (usize i = 0; i < count; ++i) writer.Write(kAxes[i], static_cast<f32>(v[i]));
        }
        template <typename V>
        void ReadComponents(ArchiveReader& reader, V& v, usize count)
        {
            for (usize i = 0; i < count; ++i)
            {
                f32 c = 0.0f;
                reader.Read(kAxes[i], c);
                v[i] = c;
            }
        }

        /// The value of `field` inside struct bytes at `base`.
        ScriptValue LoadField(const u8* base, const FieldInfo& field)
        {
            ScriptValue value = DefaultValue(field.Kind, field.Struct);
            std::visit(
                [&](auto& v)
                {
                    using T = DecayType<decltype(v)>;
                    if constexpr (IsSameV<T, std::monostate> || IsSameV<T, String>) return;
                    else if constexpr (IsSameV<T, StructValue>)
                    {
                        const StructInfo* nested = Reflection::FindStruct(field.Struct);
                        if (!nested) return;
                        v.Bytes.Resize(nested->Size);
                        Memory::Copy(v.Bytes.Raw(), base + field.Offset, nested->Size);
                    }
                    else Memory::Copy(&v, base + field.Offset, sizeof(T));
                },
                value);
            return value;
        }

        /// Writes `value` into `field` of struct bytes at `base`; ignored
        /// when the kind (or nested struct) doesn't match.
        void StoreField(u8* base, const FieldInfo& field, const ScriptValue& value)
        {
            if (KindOf(value) != field.Kind) return;
            std::visit(
                [&](const auto& v)
                {
                    using T = DecayType<decltype(v)>;
                    if constexpr (IsSameV<T, std::monostate> || IsSameV<T, String>) return;
                    else if constexpr (IsSameV<T, StructValue>)
                    {
                        const StructInfo* nested = Reflection::FindStruct(field.Struct);
                        if (!nested || v.Type != field.Struct || v.Bytes.Size() != nested->Size)
                            return;
                        Memory::Copy(base + field.Offset, v.Bytes.Raw(), nested->Size);
                    }
                    else Memory::Copy(base + field.Offset, &v, sizeof(T));
                },
                value);
        }

        /// {"struct": <name>, "fields": {<field>: <Serialize>, ...}}
        void WriteStruct(ArchiveWriter& writer, const StructValue& value)
        {
            const StructInfo* info = Reflection::FindStruct(value.Type);
            if (!info || value.Bytes.Size() != info->Size) return;

            writer.Write("struct", info->Name.View());
            writer.BeginObject("fields");
            for (const auto& field : info->Fields)
            {
                writer.BeginObject(field.Name.View());
                Serialize(writer, LoadField(value.Bytes.Raw(), field));
                writer.EndObject();
            }
            writer.EndObject();
        }

        /// Fields missing from the archive keep the struct's default, so
        /// a struct that gained a field still loads older data.
        bool ReadStruct(ArchiveReader& reader, ScriptValue& value)
        {
            String name;
            if (!reader.Read("struct", name)) return false;
            const StructInfo* info = Reflection::FindStruct(name.View());
            if (!info)
            {
                VtCoreWarnTag("Reflection", "Saved value of unknown struct `{}`", name);
                return false;
            }

            StructValue data;
            data.Type  = info->Id;
            data.Bytes = info->Default;
            if (reader.BeginObject("fields"))
            {
                for (const auto& field : info->Fields)
                {
                    bool found = reader.BeginObject(field.Name.View());
                    for (usize i = 0; !found && i < field.FormerNames.Size(); ++i)
                        found = reader.BeginObject(field.FormerNames[i].View());
                    if (!found) continue;

                    ScriptValue fieldValue;
                    if (Deserialize(reader, fieldValue))
                        StoreField(data.Bytes.Raw(), field, fieldValue);
                    reader.EndObject();
                }
                reader.EndObject();
            }
            value = Move(data);
            return true;
        }
    } // namespace

    ScriptValue DefaultValue(ValueKind kind, u32 structType)
    {
        switch (kind)
        {
            case ValueKind::eBool: return false;
            case ValueKind::eInt32: return i32{};
            case ValueKind::eUInt32: return u32{};
            case ValueKind::eUInt64: return u64{};
            case ValueKind::eInt64: return i64{};
            case ValueKind::eFloat: return f32{};
            case ValueKind::eDouble: return f64{};
            case ValueKind::eVec2: return Math::Vec2{0.0f};
            case ValueKind::eVec3: return Math::Vec3{0.0f};
            case ValueKind::eVec4: return Math::Vec4{0.0f};
            case ValueKind::eQuat: return Quat{1.0f, 0.0f, 0.0f, 0.0f};
            case ValueKind::eString: return String{};
            case ValueKind::eActor: return ActorRef{};
            case ValueKind::eAsset: return AssetRef{};
            case ValueKind::eStruct:
            {
                StructValue value;
                value.Type = structType;
                if (const StructInfo* info = Reflection::FindStruct(structType))
                    value.Bytes = info->Default;
                return value;
            }
            default: return {};
        }
    }

    StringView ValueKindName(ValueKind kind)
    {
        auto i = static_cast<usize>(kind);
        return i < Prism::Size(kKindNames) ? StringView(kKindNames[i]) : StringView("?");
    }

    StringView TypeName(ValueKind kind, u32 structType)
    {
        if (kind != ValueKind::eStruct) return ValueKindName(kind);
        const StructInfo* info = Reflection::FindStruct(structType);
        return info ? info->Name.View() : StringView("struct ?");
    }

    void Serialize(ArchiveWriter& writer, const ScriptValue& value)
    {
        writer.Write("type", static_cast<i32>(KindOf(value)));
        std::visit(
            [&](const auto& v)
            {
                using T = DecayType<decltype(v)>;
                if constexpr (IsSameV<T, std::monostate>) return;
                else if constexpr (IsSameV<T, String>) writer.Write("value", v.View());
                else if constexpr (IsSameV<T, ActorRef>) writer.Write("value", v.ID);
                else if constexpr (IsSameV<T, AssetRef>) writer.Write("value", v.Handle);
                else if constexpr (IsSameV<T, Math::Vec2>) WriteComponents(writer, v, 2);
                else if constexpr (IsSameV<T, Math::Vec3>) WriteComponents(writer, v, 3);
                else if constexpr (IsSameV<T, Math::Vec4>) WriteComponents(writer, v, 4);
                // glm::quat indexes as x, y, z, w.
                else if constexpr (IsSameV<T, Quat>) WriteComponents(writer, v, 4);
                else if constexpr (IsSameV<T, StructValue>) WriteStruct(writer, v);
                else writer.Write("value", v);
            },
            value);
    }

    bool Deserialize(ArchiveReader& reader, ScriptValue& value)
    {
        i32 type = 0;
        if (!reader.Read("type", type) || type <= 0
            || type >= static_cast<i32>(ValueKind::eCount))
            return false;
        if (static_cast<ValueKind>(type) == ValueKind::eStruct) return ReadStruct(reader, value);

        value = DefaultValue(static_cast<ValueKind>(type));
        std::visit(
            [&](auto& v)
            {
                using T = DecayType<decltype(v)>;
                if constexpr (IsSameV<T, std::monostate>) return;
                else if constexpr (IsSameV<T, ActorRef>) reader.Read("value", v.ID);
                else if constexpr (IsSameV<T, AssetRef>) reader.Read("value", v.Handle);
                else if constexpr (IsSameV<T, Math::Vec2>) ReadComponents(reader, v, 2);
                else if constexpr (IsSameV<T, Math::Vec3>) ReadComponents(reader, v, 3);
                else if constexpr (IsSameV<T, Math::Vec4>) ReadComponents(reader, v, 4);
                else if constexpr (IsSameV<T, Quat>) ReadComponents(reader, v, 4);
                else if constexpr (IsSameV<T, StructValue>) return;
                else reader.Read("value", v);
            },
            value);
        return true;
    }

    namespace Reflection
    {
        void RegisterFunction(FunctionInfo info)
        {
            for (auto& existing : FunctionList())
            {
                if (existing.Name != info.Name) continue;
                // Same Invoke means the same C++ function (Binder<Fn> is one
                // instantiation per Fn): re-registered on reload, fine.
                if (existing.Invoke != info.Invoke)
                {
                    VtCoreErrorTag("Reflection",
                                   "Register '{}': name is already taken by another function",
                                   info.Name);
                    ++s_RegistrationErrors;
                    return;
                }
                ++s_Generation;
                existing = Move(info);
                return;
            }
            ++s_Generation;
            FunctionList().PushBack(Move(info));
        }

        const FunctionInfo* FindFunction(StringView name)
        {
            for (const auto& fn : FunctionList())
                if (fn.Name == name) return &fn;
            return nullptr;
        }

        const Vector<FunctionInfo>& Functions() { return FunctionList(); }
        u64                         Generation() { return s_Generation; }

        usize RegistrationErrors() { return s_RegistrationErrors; }
        void  ResetRegistrationErrors() { s_RegistrationErrors = 0; }

        void RegisterStructInfo(StructInfo info)
        {
            for (auto& existing : StructList())
            {
                if (existing.Id != info.Id) continue;
                if (existing.Name != info.Name)
                {
                    VtCoreErrorTag("Reflection",
                                   "RegisterStruct '{}': id {} is taken by '{}' (rename one)",
                                   info.Name, info.Id, existing.Name);
                    ++s_RegistrationErrors;
                    return;
                }
                ++s_Generation;
                existing = Move(info);
                return;
            }
            ++s_Generation;
            StructList().PushBack(Move(info));
        }

        const StructInfo* FindStruct(u32 id)
        {
            if (id == 0) return nullptr;
            for (const auto& info : StructList())
                if (info.Id == id) return &info;
            return nullptr;
        }

        const StructInfo* FindStruct(StringView name)
        {
            for (const auto& info : StructList())
                if (info.Name == name) return &info;
            return nullptr;
        }

        const Vector<StructInfo>& Structs() { return StructList(); }

        ScriptValue Call(const FunctionInfo& fn, Span<const ScriptValue> args)
        {
            if (args.Size() != fn.Params.Size())
            {
                VtCoreErrorTag("Reflection", "{}: expected {} arguments, got {}", fn.Name,
                               fn.Params.Size(), args.Size());
                return {};
            }
            for (usize i = 0; i < args.Size(); ++i)
            {
                const ParamInfo& param = fn.Params[i];
                const ValueKind  kind  = KindOf(args[i]);
                const u32        type  = kind == ValueKind::eStruct
                                           ? std::get<StructValue>(args[i]).Type
                                           : 0;
                if (kind == param.Kind && type == param.Struct) continue;
                VtCoreErrorTag("Reflection", "{}: argument '{}' is {}, expected {}", fn.Name,
                               param.Name, TypeName(kind, type),
                               TypeName(param.Kind, param.Struct));
                return {};
            }
            return fn.Invoke(args);
        }

        namespace Detail
        {
            String& StringReturnSlot()
            {
                thread_local String slot;
                return slot;
            }

            void ReportParamCountMismatch(StringView function, usize expected, usize given)
            {
                VtCoreErrorTag("Reflection", "Register '{}': {} parameter names for {} parameters",
                               function, given, expected);
                ++s_RegistrationErrors;
            }
        } // namespace Detail
    } // namespace Reflection
} // namespace Vortex

