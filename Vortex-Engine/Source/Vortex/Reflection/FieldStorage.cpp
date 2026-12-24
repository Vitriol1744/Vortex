/*
 * Created by v1tr10l7 on 24.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Core/Math/Vector.hpp>

#include <variant>

module Vortex.Reflection.FieldStorage;

import Prism.Memory.Memory;

extern "C++"
{
namespace Vortex::Reflection 
{
    namespace 
    {
        template <typename T>
        bool Load(const FieldStorage& storage, const FieldInfo& field, ScriptValue& out)
        {
            T value{};
            if (!storage.ReadBytes(field, Span<u8>(reinterpret_cast<u8*>(&value), sizeof(T))))
                return false;
            out = value;
            return true;
        }
        template <typename T>
        bool Store(FieldStorage& storage, const FieldInfo& field, const T& value)
        {
            return storage.WriteBytes(field, Span<const u8>(reinterpret_cast<const u8*>(&value), sizeof(T)));
        }
    };

    bool ReadValue(const FieldStorage& storage, const FieldInfo& field, ScriptValue& out)
    {
        switch (field.Kind)
        {
            case ValueKind::eBool:
            {
                u64 raw = 0;
                if (!storage.ReadBytes(field, Span<u8>(reinterpret_cast<u8*>(&raw), storage.BoolSize())))
                    return false;
                out = raw != 0;
                return true;
            }
            case ValueKind::eInt32: return Load<i32>(storage, field, out);
            case ValueKind::eUInt32: return Load<u32>(storage, field, out);
            case ValueKind::eInt64: return Load<i64>(storage, field, out);
            case ValueKind::eUInt64: return Load<u64>(storage, field, out);
            case ValueKind::eFloat: return Load<f32>(storage, field, out);
            case ValueKind::eDouble: return Load<f64>(storage, field, out);
            case ValueKind::eVec2: return Load<Math::Vec2>(storage, field, out);
            case ValueKind::eVec3: return Load<Math::Vec3>(storage, field, out);
            case ValueKind::eVec4: return Load<Math::Vec4>(storage, field, out);
            case ValueKind::eString:
            {
                String text;
                if (!storage.ReadString(field, text)) return false;
                out = Move(text);
                return true;
            }
            case ValueKind::eEnum:
            {
                const EnumInfo* info = FindEnum(field.Struct);
                if (!info) return false;
                alignas(8) u8 buffer[8]{};
                if (!storage.ReadBytes(field, Span<u8>(buffer, info->Size))) return false;
                out = EnumValue{info->ID, LoadEnumBits(buffer, info->Size, info->Signed)};
                return true;
            }

            default: 
        }

        return false;
    }
    bool WriteValue(FieldStorage& storage, const FieldInfo& field, const ScriptValue& value)
    {
        if (KindOf(value) != field.Kind) return false;
        switch (field.Kind)
        {
            case ValueKind::eBool:
            {
                const u64 raw = std::get<bool>(value) ? 1 : 0;
                return storage.WriteBytes(field, Span<const u8>(reinterpret_cast<const u8*>(&raw), storage.BoolSize()));
            }
            case ValueKind::eInt32: return Store(storage, field, std::get<i32>(value));
            case ValueKind::eUInt32: return Store(storage, field, std::get<u32>(value));
            case ValueKind::eInt64: return Store(storage, field, std::get<i64>(value));
            case ValueKind::eUInt64: return Store(storage, field, std::get<u64>(value));
            case ValueKind::eFloat: return Store(storage, field, std::get<f32>(value));
            case ValueKind::eDouble: return Store(storage, field, std::get<f64>(value));
            case ValueKind::eVec2: return Store(storage, field, std::get<Math::Vec2>(value));
            case ValueKind::eVec3: return Store(storage, field, std::get<Math::Vec3>(value));
            case ValueKind::eVec4: return Store(storage, field, std::get<Math::Vec4>(value));
            case ValueKind::eString: return storage.WriteString(field, std::get<String>(value).View());
            case ValueKind::eEnum:
            {
                const auto& v = std::get<EnumValue>(value);
                const EnumInfo* info = FindEnum(field.Struct);
                if (!info || v.Type != info->ID) return false;

                alignas(8) u8 buffer[8]{};
                StoreEnumBits(buffer, info->Size, v.Value);
                return storage.WriteBytes(field, Span<const u8>(buffer, info->Size));

            }

            default:
        }

        return false;
    }
};
}
