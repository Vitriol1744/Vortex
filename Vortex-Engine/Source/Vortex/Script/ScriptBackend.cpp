/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Scene.hpp>

import Prism.Containers.UnorderedMap;
import Prism.Containers.Vector;
import Prism.String.String;
import Prism.String.StringView;
import Vortex.Reflection.Reflection;
import Vortex.Reflection.ScriptClass;
import Vortex.Script.ScriptBackend;

// Snapshot is ScriptBackend's key function (its first non-inline, non-pure
// virtual), so defining it here is what emits the vtable and typeinfo.
namespace Vortex
{
    const ScriptClassInfo* ScriptBackend::FindClass(StringView fullName) const
    {
        for (const auto& info : Classes())
            if (info.FullName == fullName) return &info;
        return nullptr;
    }

    ScriptSnapshot ScriptBackend::Snapshot(ScriptHandle handle, StringView className) const
    {
        ScriptSnapshot snapshot;
        const ScriptClassInfo* info = FindClass(className);
        if (!info) return snapshot;

        for (const auto& field : info->Fields)
        {
            if (HasFlag(field.Flags, FieldFlags::eTransient)) continue;

            ScriptValue value;
            if (Field(handle, field, value)) snapshot.InsertOrAssign(field.Name, Move(value));
        }
        return snapshot;
    }

    void ScriptBackend::Restore(ScriptHandle handle, StringView className,
                                const ScriptSnapshot& snapshot)
    {
        const ScriptClassInfo* info = FindClass(className);
        if (!info) return;

        for (const auto& entry : snapshot)
        {
            // By current name or a [FormerlySerializedAs] one; a field that
            // was removed or changed type keeps the new class's default.
            const FieldInfo* field = info->FindField(entry.Key);
            if (!field || HasFlag(field->Flags, FieldFlags::eTransient)) continue;
            if (KindOf(entry.Value) != field->Kind) continue;

            SetField(handle, *field, entry.Value);
        }
    }
} // namespace Vortex
