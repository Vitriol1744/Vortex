/*
 * Created by v1tr10l7 on 11.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Math/Matrix.hpp>
#include <Vortex/Core/Math/Quaternion.hpp>
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Core/Types.hpp>
#include <Vortex/Reflection/Export.hpp>
#include <Vortex/Serialization/Archive.hpp>

#include <type_traits>
#include <variant>

export module Vortex.Reflection.Reflection;

import Prism.Containers.KeyValuePair;
import Prism.Containers.Span;
import Prism.Containers.Vector;
import Prism.Core.Concepts;
import Prism.Core.TypeTraits;
import Prism.Memory.Memory;
import Prism.String.String;
import Prism.String.StringView;

/*
 * Vortex-Reflection: what data and functions look like, in one form shared
 * by every script backend, the inspector, scene files and reload snapshots.
 * Depends on Core only. Knows nothing about scripts, scenes or instances.
 */
export extern "C++"
{
    namespace Vortex
    {
        // Values -------------------------------------------------------------

        /// An actor as scripts and blueprints hold it: an id, never a
        /// pointer, so it survives reloads and saves, and is blittable to C#
        /// (`struct ActorRef { ulong ID; }`).
        struct ActorRef
        {
            u64  ID = ~0ull;
            bool IsValid() const { return ID != ~0ull; }
            bool operator==(const ActorRef&) const = default;
        };

        struct AssetRef
        {
            u64  Handle = 0;
            bool IsValid() const { return Handle != 0; }
            bool operator==(const AssetRef&) const = default;
        };

        /// A value of a reflected struct (see RegisterStruct): which struct,
        /// and its bytes exactly as the C++ type lays them out, so turning
        /// it back into the C++ type, or handing it to C#, is one copy.
        struct StructValue
        {
            /// StructInfo::Id; 0 for "no struct".
            u32        Type = 0;
            Vector<u8> Bytes;

            bool operator==(const StructValue&) const = default;
        };
        struct EnumValue 
        {
            u32 Type = 0;
            i64 Value = 0;
            bool operator==(const EnumValue&) const = default;
        };
        struct EnumEntry { String Name; i64 Value; };
        struct EnumInfo
        {
            String Name;
            u32 ID = 0;
            u8 Size = 4;
            bool Signed = false;
            bool Flags = false;
            Vector<EnumEntry> Entries;

            inline const EnumEntry* FindByName(StringView name) const
            {
                for (const auto& entry : Entries)
                    if (entry.Name == name) return &entry;
                return nullptr;
            }
            inline const EnumEntry* FindByValue(i64 value) const
            {
                for (const auto& entry : Entries)
                    if (entry.Value == value) return &entry;
                return nullptr;
            }
            inline bool IsValid(i64 v) const
            {
                if (!Flags) return FindByValue(v) != nullptr;
                i64 known = 0;
                for (const auto& entry : Entries) known |= entry.Value;
                return (v & ~known) == 0;
            }
        };

        template <typename T>
        struct EnumReflection;
        template <typename T>
        concept ReflectedEnum = IsEnumV<T> && requires(T t) 
        {
            { EnumReflection<T>::Name } -> Prism::ConvertibleTo<const char*>;
        };

        /// A plain data struct that can cross into scripts: it names itself
        /// for reflection,
        ///
        ///   struct RaycastHit { ...; static constexpr const char* ReflectionName = "RaycastHit"; };
        ///
        /// and is registered once with Reflection::RegisterStruct before any
        /// function that takes or returns it.
        template <typename T>
        concept ReflectedStruct = requires {
            { T::ReflectionName } -> Prism::ConvertibleTo<const char*>;
        };

        /// FNV-1a of the name, never 0: the same in every module and shared
        /// library, with no registration-order dependency.
        constexpr u32 StructIdFromName(const char* name)
        {
            u32 hash = 2166136261u;
            for (; *name; ++name) hash = (hash ^ static_cast<u8>(*name)) * 16777619u;
            return hash ? hash : 1u;
        }

        /// The struct id of T, or 0 when T isn't a reflected struct.
        template <typename T>
        constexpr u32 TypeIdOf()
        {
            using U = RemoveCvRefType<T>;
            if constexpr (ReflectedStruct<U>) return StructIdFromName(U::ReflectionName);
            else if constexpr (ReflectedEnum<U>) return StructIdFromName(EnumReflection<U>::Name);
            else return 0;
        }

        /// Index of the matching ScriptValue alternative: same order in both.
        enum class ValueKind : u8
        {
            eNone,
            eBool,
            eInt32,
            eUInt32,
            eUInt64,
            eInt64,
            eFloat,
            eDouble,
            eVec2,
            eVec3,
            eVec4,
            eQuat,
            eString,
            eActor,
            eAsset,
            /// A reflected struct; which one is carried next to the kind
            /// (StructValue::Type, ParamInfo::Struct, FieldInfo::Struct...).
            eStruct,
            eEnum,
            /// Column-major, like glm and Vortex.Matrix4. After eEnum, not
            /// with the vectors: kinds are saved by number.
            eMat4,
            eCount,
        };

        using ScriptValue
            = std::variant<std::monostate, bool, i32, u32, u64, i64, f32, f64, Math::Vec2,
                           Math::Vec3, Math::Vec4, Quat, String, ActorRef, AssetRef,
                           StructValue, EnumValue, Mat4>;

        static_assert(std::variant_size_v<ScriptValue>
                      == static_cast<usize>(ValueKind::eCount));

        inline ValueKind KindOf(const ScriptValue& value)
        {
            return static_cast<ValueKind>(value.index());
        }

        template <typename T>
        constexpr ValueKind ValueKindOf()
        {
            using U = RemoveCvRefType<T>;
            if constexpr (IsVoidV<U>) return ValueKind::eNone;
            else if constexpr (IsSameV<U, bool>) return ValueKind::eBool;
            else if constexpr (IsSameV<U, i32>) return ValueKind::eInt32;
            else if constexpr (IsSameV<U, u32>) return ValueKind::eUInt32;
            else if constexpr (IsSameV<U, u64>) return ValueKind::eUInt64;
            else if constexpr (IsSameV<U, i64>) return ValueKind::eInt64;
            else if constexpr (IsSameV<U, f32>) return ValueKind::eFloat;
            else if constexpr (IsSameV<U, f64>) return ValueKind::eDouble;
            else if constexpr (ReflectedEnum<U>) return ValueKind::eEnum;
            else if constexpr (IsSameV<U, Math::Vec2>) return ValueKind::eVec2;
            else if constexpr (IsSameV<U, Math::Vec3>) return ValueKind::eVec3;
            else if constexpr (IsSameV<U, Math::Vec4>) return ValueKind::eVec4;
            else if constexpr (IsSameV<U, Quat>) return ValueKind::eQuat;
            else if constexpr (IsSameV<U, Mat4>) return ValueKind::eMat4;
            else if constexpr (IsSameV<U, String>) return ValueKind::eString;
            else if constexpr (IsSameV<U, ActorRef>) return ValueKind::eActor;
            else if constexpr (IsSameV<U, AssetRef>) return ValueKind::eAsset;
            else if constexpr (ReflectedStruct<U>) return ValueKind::eStruct;
            else
                static_assert(sizeof(U) == 0,
                              "this type can't cross into scripts (structs need a "
                              "ReflectionName and Reflection::RegisterStruct)");
        }

        /// A value of `kind` with its natural default (identity quaternion,
        /// invalid ActorRef...). eNone gives monostate. For eStruct,
        /// `structType` picks the struct; its registered default is used.
        VT_REFLECTION_API ScriptValue DefaultValue(ValueKind kind, u32 structType = 0);
        /// "float", "Vector3", "Actor"...: inspector labels, blueprint pin tooltips.
        VT_REFLECTION_API StringView  ValueKindName(ValueKind kind);
        /// ValueKindName, but the struct's own name for eStruct ("Transform").
        VT_REFLECTION_API StringView  TypeName(ValueKind kind, u32 structType);

        /// Writes {"type": <ValueKind>, "value": ...}; vectors and quaternions
        /// as {"x","y","z","w"}; structs as {"struct": <name>, "fields": {...}}
        /// by field name, so a reordered or grown struct still loads. Used by
        /// ScriptComponent and blueprint assets.
        VT_REFLECTION_API void Serialize(ArchiveWriter& writer, const ScriptValue& value);
        VT_REFLECTION_API bool Deserialize(ArchiveReader& reader, ScriptValue& value);

        // Fields ---------------------------------------------------------------

        /// Mirrors the C# inspector attributes ([HideInInspector],
        /// [ReadOnlyInInspector], [Multiline]...). Backends fill these in
        /// once per load; nothing reads managed attributes at runtime.
        enum class FieldFlags : u32
        {
            eNone        = 0,
            /// Not saved in scenes or snapshots ([NonSerialized]).
            eTransient   = 1 << 0,
            eHidden      = 1 << 1,
            eReadOnly    = 1 << 2,
            eMultiline   = 1 << 3,
            /// A Vec3/Vec4 edited as a color ([ColorUsage]).
            eColor       = 1 << 4,
            eColorHdr    = 1 << 5,
        };
        constexpr FieldFlags operator|(FieldFlags a, FieldFlags b)
        {
            return static_cast<FieldFlags>(static_cast<u32>(a) | static_cast<u32>(b));
        }
        constexpr bool HasFlag(FieldFlags set, FieldFlags flag)
        {
            return (static_cast<u32>(set) & static_cast<u32>(flag)) != 0;
        }

        /// How the inspector draws a field. Everything optional.
        struct FieldDisplay
        {
            String      Tooltip{};
            /// A section title drawn above this field ([Header]).
            String      Header{};
            f32         SpaceBefore = 0.0f;
            /// [Range]/[Min]: monostate when unbounded.
            ScriptValue Min{};
            ScriptValue Max{};
            u32         MultilineRows = 0;
        };

        /// A field of a script class (C#, native C++, blueprint variable) or
        /// of a reflected engine type.
        struct FieldInfo
        {
            String         Name{};
            ValueKind      Kind = ValueKind::eNone;
            /// The backend's own type name ("System.Single"), for display.
            String         TypeName{};
            /// What a new instance starts with; the inspector shows edits
            /// against it and only differences are saved.
            ScriptValue    Default{};
            FieldFlags     Flags = FieldFlags::eNone;
            FieldDisplay   Display{};
            /// [FormerlySerializedAs]: saved data under these names still
            /// loads into this field (scene overrides and reload snapshots).
            Vector<String> FormerNames;
            /// Byte offset in a C++ object (native scripts, engine types);
            /// unused for managed and blueprint fields.
            usize          Offset = 0;
            /// StructInfo::Id when Kind is eStruct.
            u32            Struct = 0;

            /// Whether saved data under `name` belongs to this field.
            bool Matches(StringView name) const
            {
                if (Name == name) return true;
                for (const auto& former : FormerNames)
                    if (former == name) return true;
                return false;
            }
        };

        // Structs ------------------------------------------------------------

        /// A plain data struct scripts can pass around (Transform,
        /// RaycastHit...): its layout, so values can be copied, drawn and
        /// saved field by field.
        struct StructInfo
        {
            String            Name{};
            u32               Id    = 0;
            usize             Size  = 0;
            usize             Align = 0;
            /// Kind, Offset and Default of every field; Default is read
            /// from a value-initialized instance.
            Vector<FieldInfo> Fields;
            /// The bytes of a value-initialized instance.
            Vector<u8>        Default;

            const FieldInfo*  FindField(StringView name) const
            {
                for (const auto& field : Fields)
                    if (field.Matches(name)) return &field;
                return nullptr;
            }
        };

        // Functions ------------------------------------------------------------

        struct ParamInfo
        {
            String      Name{};
            ValueKind   Kind = ValueKind::eNone;
            /// What a blueprint pin shows when nothing is connected.
            ScriptValue Default{};
            /// StructInfo::Id when Kind is eStruct.
            u32         Struct = 0;
            /// A borrowed array of Kind (Span<const T>): native callers only.
            bool        IsSpan = false;
        };

        /// A function scripts can call: today an engine function (ScriptApi);
        /// the same shape describes a script's public methods.
        struct FunctionInfo
        {
            /// "Transform.SetTranslation". The part before the last dot is the
            /// category: C# field Native.Transform_SetTranslation, blueprint
            /// node "Set Translation" under "Transform".
            String            Name{};
            ValueKind         Return = ValueKind::eNone;
            /// StructInfo::Id when Return is eStruct.
            u32               ReturnStruct = 0;
            Vector<ParamInfo> Params;
            /// No side effects: a blueprint node without exec pins.
            bool              Pure = false;
            /// Takes spans, which a ScriptValue can't hold: no Invoke, so
            /// blueprints and Call() can't use it; scripts reach it through
            /// NativeThunk only.
            bool              NativeOnly = false;
            String            Tooltip{};

            /// Generic call (blueprint VM, cross-language Invoke). Call it
            /// through Reflection::Call, which checks the arguments.
            ScriptValue (*Invoke)(Span<const ScriptValue> args) = nullptr;
            /// C ABI entry point: the arguments by value (structs over 16
            /// bytes as `const T*`), then `R* out` when something is
            /// returned. What C#'s `delegate* unmanaged` binds to.
            void*             NativeThunk = nullptr;
        };

        namespace Reflection
        {
            /// Same name and same C++ function again (a reload) replaces the
            /// earlier entry. Same name, different function is a mistake: it is
            /// refused and counted in RegistrationErrors().
            VT_REFLECTION_API void                        RegisterFunction(FunctionInfo info);
            VT_REFLECTION_API const FunctionInfo*         FindFunction(StringView name);
            VT_REFLECTION_API const Vector<FunctionInfo>& Functions();
            /// Changes whenever the function or struct list does; binding
            /// generators and the blueprint node palette cache against it.
            VT_REFLECTION_API u64                         Generation();

            VT_REFLECTION_API void                      RegisterEnumInfo(EnumInfo info);
            VT_REFLECTION_API const EnumInfo*                      FindEnum(u32 id);
            VT_REFLECTION_API const EnumInfo*                      FindEnum(StringView name);
            VT_REFLECTION_API const Vector<EnumInfo>&                      Enums();

            VT_REFLECTION_API String EnumValueName(const EnumInfo& info, i64 value);
            VT_REFLECTION_API bool ParseEnumValue(const EnumInfo& info, StringView text, i64& out);
            inline i64 LoadEnumBits(const void* src, usize size, bool isSigned)
            {
                u64 raw = 0;
                Memory::Copy(&raw, src, size);
                if (isSigned && size < 8)
                {
                    const u64 sign = 1ull << (size * 8 - 1);
                    raw = (raw ^ sign) - sign;
                }

                return static_cast<i64>(raw);
            }
            inline void StoreEnumBits(void* dst, usize size, i64 value) { Memory::Copy(dst, &value, size);}
            template <ReflectedEnum T>
            inline bool IsValidEnum(T value)
            {
                const EnumInfo* info = FindEnum(TypeIdOf<T>());
                return !info || info->IsValid(static_cast<i64>(value));
            }
            /// Same id again replaces the earlier entry. A struct with a
            /// different name whose id is taken (hash collision) is refused,
            /// logged and counted in RegistrationErrors(). Prefer
            /// RegisterStruct<T>.
            VT_REFLECTION_API void                      RegisterStructInfo(StructInfo info);
            VT_REFLECTION_API const StructInfo*         FindStruct(u32 id);
            VT_REFLECTION_API const StructInfo*         FindStruct(StringView name);
            VT_REFLECTION_API const Vector<StructInfo>& Structs();

            /// Registration mistakes (wrong parameter-name count, a name or
            /// struct id taken by something else) are bugs in the binding
            /// code, not runtime failures: each one is logged where it
            /// happens, the offending entry is left out, and the count goes
            /// up so the caller can check once after registering everything:
            ///
            ///   Reflection::ResetRegistrationErrors();
            ///   ScriptAPI::RegisterComponents();
            ///   if (usize errors = Reflection::RegistrationErrors()) ...
            ///
            /// Errors never reset on their own: reset before each pass so a
            /// reload doesn't count the same mistakes twice.
            VT_REFLECTION_API usize RegistrationErrors();
            VT_REFLECTION_API void  ResetRegistrationErrors();

            /// Checks arity, kinds and struct types (logs and returns
            /// monostate on a mismatch), then calls `fn.Invoke`.
            VT_REFLECTION_API ScriptValue Call(const FunctionInfo&          fn,
                                               Span<const ScriptValue> args);

            /// A C++ value as a ScriptValue; structs are copied into a
            /// StructValue.
            template <typename T>
            ScriptValue ToValue(const T& value)
            {
                using U = RemoveCvRefType<T>;
                if constexpr (ReflectedStruct<U>)
                {
                    StructValue out;
                    out.Type = TypeIdOf<U>();
                    out.Bytes.Resize(sizeof(U));
                    Memory::Copy(out.Bytes.Raw(), &value, sizeof(U));
                    return ScriptValue(Move(out));
                }
                else if constexpr (ReflectedEnum<U>)
                    return EnumValue{TypeIdOf<U>(), static_cast<i64>(value)};
                else return ScriptValue(value);
            }

            /// A ScriptValue as a C++ value. It must hold a T (Call checks
            /// that); a struct of another type or size gives a
            /// value-initialized T instead of reading garbage.
            template <typename T>
            RemoveCvRefType<T> FromValue(const ScriptValue& value)
            {
                using U = RemoveCvRefType<T>;
                if constexpr (ReflectedStruct<U>)
                {
                    U           out{};
                    const auto& data = std::get<StructValue>(value);
                    if (data.Type == TypeIdOf<U>() && data.Bytes.Size() == sizeof(U))
                        Memory::Copy(&out, data.Bytes.Raw(), sizeof(U));
                    return out;
                }
                else if constexpr (ReflectedEnum<U>)
                    return static_cast<U>(std::get<EnumValue>(value).Value);
                else return std::get<U>(value);
            }

            /// One field of a reflected struct, for RegisterStruct:
            ///
            ///   Reflection::Field(&RaycastHit::Distance, "Distance")
            ///
            /// Offset and default come from a value-initialized T.
            template <typename T, typename M>
            FieldInfo Field(M T::* member, const char* name)
            {
                static const T sample{};
                FieldInfo      field;
                field.Name   = String(name);
                field.Kind   = ValueKindOf<M>();
                field.Struct = TypeIdOf<M>();
                field.Offset = static_cast<usize>(
                    reinterpret_cast<const u8*>(&(sample.*member))
                    - reinterpret_cast<const u8*>(&sample));
                field.Default = ToValue(sample.*member);
                return field;
            }

            /// Registers a plain data struct so functions can take and
            /// return it by value, and blueprints, the inspector and scene
            /// files can see its fields:
            ///
            ///   Reflection::RegisterStruct<RaycastHit>({
            ///       Reflection::Field(&RaycastHit::Point, "Point"),
            ///       Reflection::Field(&RaycastHit::Distance, "Distance"),
            ///   });
            ///
            /// Register it before the functions that use it (their parameter
            /// defaults come from here). Values are copied as bytes and C#
            /// mirrors the layout, hence the two asserts: no String, no
            /// virtuals, no references. Nested reflected structs are fine.
            template <ReflectedStruct T>
            void RegisterStruct(InitializerList<FieldInfo> fields)
            {
                static_assert(IsTriviallyCopyableV<T>,
                              "reflected structs are copied as bytes: no String, Vector, "
                              "or user-defined copy");
                static_assert(IsStandardLayoutV<T>,
                              "reflected structs need a C-compatible layout: C# mirrors it");

                StructInfo info;
                info.Name  = String(T::ReflectionName);
                info.Id    = TypeIdOf<T>();
                info.Size  = sizeof(T);
                info.Align = alignof(T);
                for (const auto& field : fields) info.Fields.PushBack(field);

                const T sample{};
                info.Default.Resize(sizeof(T));
                Memory::Copy(info.Default.Raw(), &sample, sizeof(T));
                RegisterStructInfo(Move(info));
            }
            template <ReflectedEnum T>
            inline void RegisterEnum(InitializerList<Prism::KeyValuePair<const char*, T>> entries, bool flags = false)
            {
                EnumInfo info;
                info.Name = String(EnumReflection<T>::Name);
                info.ID = TypeIdOf<T>();
                info.Size = sizeof(T);
                info.Signed = IsSignedV<Prism::UnderlyingType<T>>;
                info.Flags = flags;
                for (auto& [name, value] : entries)
                    info.Entries.PushBack({String(name), static_cast<i64>(value)});
                RegisterEnumInfo(Move(info));
            }

            /// How a String crosses the C ABI: UTF-8, not null-terminated,
            /// so always read Size bytes. Mirrors `Vortex.NativeStringView` in
            /// Vortex-ScriptCore. A String parameter arrives as one, a String
            /// result is written to the thunk's `AbiString* out`.
            struct AbiString
            {
                const char* Data = nullptr;
                u64         Size = 0;
            };

            /// How a Span<const T> parameter crosses the C ABI: a pointer
            /// to Count elements laid out as T, borrowed for the call only
            /// (copy what you keep). Mirrors `Vortex.NativeSpan`. The element
            /// type isn't checked: the C# side must pass the matching struct.
            struct AbiSpan
            {
                const void* Data  = nullptr;
                u64         Count = 0;
            };

            namespace Detail
            {
                VT_REFLECTION_API bool CheckEnumArg(StringView function, StringView param, u32 enumID, i64 value);
                template <typename T>
                inline constexpr bool IsEnumArg = ReflectedEnum<RemoveCvRefType<T>>;
                /// Out of line so the exported template needs no macros.
                /// Logs and counts in RegistrationErrors().
                VT_REFLECTION_API void ReportParamCountMismatch(StringView function,
                                                                usize expected, usize given);

                /// Structs over 16 bytes cross the C ABI as `const T*`: SysV
                /// passes them in memory anyway and Win64 by hidden
                /// reference, so a pointer costs nothing and C# can pass
                /// `&value`. Smaller ones travel in registers, by value.
                template <typename T>
                inline constexpr bool PassByPointer
                    = (ReflectedStruct<RemoveCvRefType<T>> || IsSameV<RemoveCvRefType<T>, Mat4>)
                   && (sizeof(RemoveCvRefType<T>) > 16);

                template <typename T>
                struct SpanTraits
                {
                    static constexpr bool IsSpan = false;
                    using Element                = void;
                };
                template <typename E>
                struct SpanTraits<Span<const E>>
                {
                    static constexpr bool IsSpan = true;
                    using Element                = E;
                };
                template <typename T>
                inline constexpr bool IsSpanArg = SpanTraits<RemoveCvRefType<T>>::IsSpan;
                template <typename T>
                using SpanElement = typename SpanTraits<RemoveCvRefType<T>>::Element;

                /// The kind and struct id a parameter is described with: a
                /// span's are its element's.
                template <typename T>
                constexpr ValueKind ParamKindOf()
                {
                    if constexpr (IsSpanArg<T>)
                    {
                        using E = SpanElement<T>;
                        static_assert(IsTriviallyCopyableV<E> && !IsSameV<E, String>,
                                      "span elements are read in place: plain data only");
                        return ValueKindOf<E>();
                    }
                    else return ValueKindOf<T>();
                }
                template <typename T>
                constexpr u32 ParamTypeIdOf()
                {
                    if constexpr (IsSpanArg<T>) return TypeIdOf<SpanElement<T>>();
                    else return TypeIdOf<T>();
                }

                template <typename T>
                inline constexpr bool IsStringArg = IsSameV<RemoveCvRefType<T>, String>;

                template <typename T>
                using AbiType = Prism::ConditionalType<
                    IsStringArg<T>, AbiString,
                    Prism::ConditionalType<
                        IsSpanArg<T>, AbiSpan,
                        Prism::ConditionalType<PassByPointer<T>, const RemoveCvRefType<T>*, T>>>;

                /// What the out pointer of a non-void thunk points at.
                template <typename R>
                using AbiResult = Prism::ConditionalType<IsStringArg<R>, AbiString, R>;

                template <typename T>
                decltype(auto) FromAbi(AbiType<T> value)
                {
                    if constexpr (IsStringArg<T>)
                        return String(StringView(value.Data, static_cast<usize>(value.Size)));
                    else if constexpr (IsSpanArg<T>)
                    {
                        using E = SpanElement<T>;
                        // Null with a count would be read: treat it as empty.
                        if (!value.Data) return Span<const E>();
                        return Span<const E>(static_cast<const E*>(value.Data),
                                             static_cast<usize>(value.Count));
                    }
                    else if constexpr (PassByPointer<T>) return *value;
                    else return value;
                }

                /// Where a String result lives until the caller has copied
                /// it: one per thread, shared by every thunk, valid until the
                /// next String-returning call on that thread. Out of line so
                /// all instantiations share it.
                VT_REFLECTION_API String& StringReturnSlot();

                template <auto Fn>
                struct Binder;

                template <typename R, typename... A, R (*Fn)(A...)>
                struct Binder<Fn>
                {
                    using Result = R;
                    static constexpr usize Arity        = sizeof...(A);
                    /// Some parameter needs converting on the way in (String,
                    /// or a struct passed by pointer), so Fn can't be the thunk.
                    static constexpr bool  NeedsAdapter = ((!IsSameV<AbiType<A>, A> || IsEnumArg<A>) || ...);
                    static constexpr bool  NativeOnly   = (IsSpanArg<A> || ...);

                    inline static String s_Name;
                    inline static Vector<String> s_ParamNames;

                    template <usize... I>
                    static ScriptValue CallUnpacked(Span<const ScriptValue> args,
                                                    IndexSequence<I...>)
                    {
                        if constexpr (IsVoidV<R>)
                        {
                            Fn(FromValue<A>(args[I])...);
                            return {};
                        }
                        else return ToValue(Fn(FromValue<A>(args[I])...));
                    }
                    static ScriptValue Invoke(Span<const ScriptValue> args)
                        requires(!NativeOnly)
                    {
                        return CallUnpacked(args, IndexSequenceFor<A...>{});
                    }

                    static bool EnumArgsValid(const AbiType<A>&... args)
                    {
                        usize i = 0;
                        bool ok = true;
                        (
                            [&]
                            {
                                if constexpr (IsEnumArg<A>)
                                    ok = ok && CheckEnumArg(s_Name.View(), i < s_ParamNames.Size() ? s_ParamNames[i].View() : StringView("?"),
                                            TypeIdOf<A>(), static_cast<i64>(args));
                                    ++i;
                            }(),
                        ...);
                        return ok;
                    }
                    /// Struct returns aren't portable across `delegate*
                    /// unmanaged`; an out pointer is.
                    static void AbiThunk(AbiType<A>... args) 
                    { 
                        if (!EnumArgsValid(args...)) return;
                        Fn(FromAbi<A>(args)...); 
                    }
                    static void AbiThunkWithResult(AbiType<A>... args, AbiResult<R>* out)
                    {
                        if (!EnumArgsValid(args...))
                        {
                            *out = AbiResult<R>{};
                            return;
                        }
                        if constexpr (IsStringArg<R>)
                        {
                            String& slot = StringReturnSlot();
                            slot         = Fn(FromAbi<A>(args)...);
                            *out         = {slot.Raw(), static_cast<u64>(slot.Size())};
                        }
                        else *out = Fn(FromAbi<A>(args)...);
                    }
                    static void* Thunk()
                    {
                        if constexpr (!IsVoidV<R>)
                            return reinterpret_cast<void*>(&AbiThunkWithResult);
                        else if constexpr (NeedsAdapter)
                            return reinterpret_cast<void*>(&AbiThunk);
                        else return reinterpret_cast<void*>(Fn);
                    }

                    /// `names` must hold Arity names (Register checks first).
                    static Vector<ParamInfo> Params(InitializerList<const char*> names)
                    {
                        Vector<ParamInfo> params;
                        constexpr ValueKind kinds[]   = {ParamKindOf<A>()..., ValueKind::eNone};
                        constexpr u32       structs[] = {ParamTypeIdOf<A>()..., 0u};
                        constexpr bool      spans[]   = {IsSpanArg<A>..., false};
                        usize               i         = 0;
                        for (const char* name : names)
                        {
                            params.PushBack({String(name), kinds[i],
                                             DefaultValue(kinds[i], structs[i]), structs[i],
                                             spans[i]});
                            ++i;
                        }
                        return params;
                    }
                };
            } // namespace Detail

            /// Registers a plain C++ function. Every parameter and the return
            /// type must be a ScriptValue alternative or a registered struct
            /// (RegisterStruct), by value:
            ///
            ///   Reflection::Register<&ScriptApi::Transform::SetTranslation>(
            ///       "Transform.SetTranslation", {"actor", "translation"});
            ///
            /// String parameters and results cross the C ABI as AbiString,
            /// Span<const T> parameters as AbiSpan (see there); every
            /// registered function gets a NativeThunk. A function taking a
            /// span is NativeOnly: there is no ScriptValue for arrays yet.
            template <auto Fn>
            void Register(StringView name, InitializerList<const char*> paramNames,
                          bool pure = false, StringView tooltip = {})
            {
                using B = Detail::Binder<Fn>;
                // A function whose parameters can't be named is left out
                // rather than registered with none: calls to it would only
                // fail later, far from the mistake.
                if (paramNames.size() != B::Arity)
                {
                    Detail::ReportParamCountMismatch(name, B::Arity, paramNames.size());
                    return;
                }

                FunctionInfo info;
                info.Name         = String(name);
                info.Return       = ValueKindOf<typename B::Result>();
                info.ReturnStruct = TypeIdOf<typename B::Result>();
                info.Params       = B::Params(paramNames);
                info.Pure         = pure;
                info.Tooltip      = String(tooltip);
                if constexpr (B::NativeOnly) info.NativeOnly = true;
                else info.Invoke = &B::Invoke;
                info.NativeThunk  = B::Thunk();

                B::s_Name = String(name);
                B::s_ParamNames.Clear();
                for (const char* param : paramNames) B::s_ParamNames.PushBack(String(param));
                RegisterFunction(Move(info));
            }
        } // namespace Reflection
    } // namespace Vortex
}

