/*
 * Created by v1tr10l7 on 13.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Timestep.hpp>
namespace Vortex { class Scene; };

export module Vortex.Scene.SceneSystem;

import Prism.Containers.Span;
import Prism.Containers.Vector;
import Prism.Memory.Scope; 

export extern "C++" namespace Vortex
{
    /// Something that runs alongside a scene while it plays.
    /// One instance per scene, so per-scene state lives here.
    ///
    /// extern "C++" attaches it to the global module, so Scene.hpp can
    /// forward-declare it instead of importing this module: Physics includes
    /// Scene.hpp without linking Vortex-Scene, and can't see its modules.
    extern "C++" class SceneSystem
    {
      public:
        virtual ~SceneSystem() = default;

        virtual void OnRuntimeStart(Scene&) {}
        virtual void OnRuntimeUpdate(Scene&, Timestep) {}
        virtual void OnRuntimeStop(Scene&) {}
    };

    using SceneSystemFactory = Scope<SceneSystem> (*)();

    namespace SceneSystemOrder
    {
        inline constexpr i32 eEarly = -100;
        inline constexpr i32 eScripts = 0;
        inline constexpr i32 eLate = 100;
    }

    struct SceneSystemEntry
    {
        String Name{};
        i32 Order = SceneSystemOrder::eScripts;
        SceneSystemFactory Create = nullptr;
    };

    /// Filled in at startup by modules above Scene (Script, later others).
    /// Every new Scene creates one instance from each factory.
    namespace SceneSystemRegistry
    {
        void Register(SceneSystemEntry entry);

        template <typename T>
        void Register(i32 order = SceneSystemOrder::eScripts)
        {
            Register({String(T::StaticName), order, []() -> Scope<SceneSystem> { return CreateScope<T>(); }});
        }

        bool Unregister(StringView name);
        void Clear();

        Span<const SceneSystemEntry> All();
        const SceneSystemEntry* Find(StringView name);
    };
} // namespace Vortex
