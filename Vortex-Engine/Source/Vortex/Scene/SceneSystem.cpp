/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Scene/Scene.hpp>

import Prism.Containers.Span;
import Vortex.Scene.SceneSystem;

namespace Vortex::SceneSystemRegistry
{
    static Vector<SceneSystemEntry> s_SceneSystemEntries;
    static bool CanRemove(StringView what)
    {
        if (Scene::PlayingCount() == 0) return true;

        VtCoreError("SceneSystemRegistry: can't {} while {} scene(s) are playing", what, Scene::PlayingCount());
        return false;
    }

    void Register(SceneSystemEntry entry)
    {
        VtCoreAssertMsg(!entry.Name.Empty(), "SceneSystemRegistry: entry has no name");
        VtCoreAssertMsg(entry.Create, "SceneSystemRegistry: entry has no factory");

        auto& entries = s_SceneSystemEntries;
        for (auto it = entries.begin(); it != entries.end(); ++it)
        {
            if (it->Name != entry.Name) continue;
            entries.Erase(it);
            break;
        }

        auto pos = entries.begin();
        while (pos != entries.end() && pos->Order <= entry.Order) ++pos;

        VtCoreTrace("SceneSystemRegistry: registered `{}` (order {})", entry.Name, entry.Order);
        entries.Insert(pos, Move(entry));
    }
    bool Unregister(StringView name)
    {
        if (!CanRemove("unregister")) return false;

        auto& entries = s_SceneSystemEntries;
        for (auto it = entries.begin(); it != entries.end(); ++it)
        {
            if (it->Name != name) continue;
            entries.Erase(it);
            return true;
        }

        return false;
    }

    void Clear()
    {
        if (!CanRemove("clear")) return;
        s_SceneSystemEntries.Clear();
    }

    Span<const SceneSystemEntry> All()
    {
        auto& entries = s_SceneSystemEntries;
        return Span<const SceneSystemEntry>(entries.begin(), entries.Size());
    }

    const SceneSystemEntry* Find(StringView name)
    {
        for (const auto& entry : s_SceneSystemEntries)
            if (entry.Name == name) return &entry;
        return nullptr;
    }
};
