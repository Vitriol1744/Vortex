/*
 * Created by v1tr10l7 on 01.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
namespace Vortex
{
    /// <summary>The active scene.</summary>
    public static class Scene
    {
        // Native's "no such actor": 0 is a valid actor ID.
        private const ulong NoActor = ulong.MaxValue;

        /// <summary>The first actor tagged <paramref name="tag"/>, or null.</summary>
        public static Actor? FindActorByTag(string tag)
        {
            ulong id;
            unsafe { id = Native.Scene_FindActorByTag(tag); }
            return id == NoActor ? null : new Actor(id);
        }
    }
}
