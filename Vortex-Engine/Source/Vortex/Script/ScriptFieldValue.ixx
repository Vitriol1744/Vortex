/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Scene/Components.hpp>

#include <variant>

export module Vortex.Script.ScriptFieldValue;

import Vortex.Reflection.Reflection;

/*
 * Between ScriptComponent's stored edits (ScriptFieldValue: a type tag and
 * raw bytes) and reflection values (ScriptValue). Goes away once
 * ScriptComponent stores ScriptValue directly.
 */
export namespace Vortex
{
    /// Monostate for an untyped value.
    inline ScriptValue ToScriptValue(const ScriptFieldValue& field)
    {
        switch (field.Type)
        {
            // Stored as a 32-bit 0/1, like the managed side marshals it.
            case ScriptFieldType::eBool: return field.Get<i32>() != 0;
            case ScriptFieldType::eInt32: return field.Get<i32>();
            case ScriptFieldType::eUInt32: return field.Get<u32>();
            case ScriptFieldType::eInt64: return field.Get<i64>();
            case ScriptFieldType::eFloat: return field.Get<f32>();
            case ScriptFieldType::eDouble: return field.Get<f64>();
            case ScriptFieldType::eVector2: return field.Get<Math::Vec2>();
            case ScriptFieldType::eVector3: return field.Get<Math::Vec3>();
            case ScriptFieldType::eVector4: return field.Get<Math::Vec4>();
            case ScriptFieldType::eString: return field.Text;
            case ScriptFieldType::eEnum: 
            {
                StringView text = field.Text.View();
                usize colon = 0;
                while (colon < text.Size() && text[colon] != ':') ++colon;

                const EnumInfo* info = Reflection::FindEnum(text.Substr(0, colon));
                if (!info) return {};
                EnumValue value{info->ID, field.Get<i64>()};
                if (colon < text.Size())
                    Reflection::ParseEnumValue(*info, text.Substr(colon + 1), value.Value);
                return value;
            }
            default: return {};
        }
    }

    /// Whether ScriptFieldValue can hold a value of `kind` (so the editor
    /// can save edits to it): no quaternions or actor/asset refs yet.
    constexpr bool IsStorableKind(ValueKind kind)
    {
        switch (kind)
        {
            case ValueKind::eBool:
            case ValueKind::eInt32:
            case ValueKind::eUInt32:
            case ValueKind::eInt64:
            case ValueKind::eFloat:
            case ValueKind::eDouble:
            case ValueKind::eVec2:
            case ValueKind::eVec3:
            case ValueKind::eVec4:
            case ValueKind::eString: 
            case ValueKind::eEnum: 
                return true;
            default: return false;
        }
    }

    /// Writes `value` into `out` (Type, Data/Text; Name is left alone).
    /// False, and `out` unchanged, for a kind it can't store.
    inline bool FromScriptValue(const ScriptValue& value, ScriptFieldValue& out)
    {
        switch (KindOf(value))
        {
            case ValueKind::eBool:
                out.Type = ScriptFieldType::eBool;
                out.Set<i32>(std::get<bool>(value) ? 1 : 0);
                return true;
            case ValueKind::eInt32:
                out.Type = ScriptFieldType::eInt32;
                out.Set(std::get<i32>(value));
                return true;
            case ValueKind::eUInt32:
                out.Type = ScriptFieldType::eUInt32;
                out.Set(std::get<u32>(value));
                return true;
            case ValueKind::eInt64:
                out.Type = ScriptFieldType::eInt64;
                out.Set(std::get<i64>(value));
                return true;
            case ValueKind::eFloat:
                out.Type = ScriptFieldType::eFloat;
                out.Set(std::get<f32>(value));
                return true;
            case ValueKind::eDouble:
                out.Type = ScriptFieldType::eDouble;
                out.Set(std::get<f64>(value));
                return true;
            case ValueKind::eVec2:
                out.Type = ScriptFieldType::eVector2;
                out.Set(std::get<Math::Vec2>(value));
                return true;
            case ValueKind::eVec3:
                out.Type = ScriptFieldType::eVector3;
                out.Set(std::get<Math::Vec3>(value));
                return true;
            case ValueKind::eVec4:
                out.Type = ScriptFieldType::eVector4;
                out.Set(std::get<Math::Vec4>(value));
                return true;
            case ValueKind::eString:
                out.Type = ScriptFieldType::eString;
                out.Text = std::get<String>(value);
                return true;
            case ValueKind::eEnum:
            {
                const auto& v = std::get<EnumValue>(value);
                const EnumInfo* info = Reflection::FindEnum(v.Type);
                if (!info) return false;

                out.Type = ScriptFieldType::eEnum;
                out.Set(v.Value);
                out.Text = info->Name;
                out.Text += ':';
                out.Text += Reflection::EnumValueName(*info, v.Value).View();
                return true;
            }
            default: return false;
        }
    }
} // namespace Vortex
