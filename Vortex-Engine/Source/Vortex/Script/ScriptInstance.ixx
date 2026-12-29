/*
 * Created by v1tr10l7 on 13.09.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Core.hpp>

// Coral's headers use std::vector without including it.
#include <vector>

#include <Coral/ManagedObject.hpp>
#include <Coral/Type.hpp>

export module Vortex.Script.ScriptInstance;

import Prism.String.StringView;
import Vortex.Reflection.ScriptClass;

/*
 * One C# script object, owned by the C# backend (CoralBackend.cpp). Nothing
 * else should import this: the rest of the engine sees instances only as
 * ScriptHandles.
 */
export namespace Vortex
{
    class ScriptInstance
    {
      public:
        ScriptInstance(Coral::Type& type, u64 entityID)
        { m_Instance = type.CreateInstance(entityID); }

        template <typename... Args>
        void Invoke(StringView methodName, Args&&... args)
        { m_Instance.InvokeMethod(methodName.Raw(), Forward<Args>(args)...); }

        void InvokeOnCreate() { Invoke("OnCreate"); }
        void InvokeOnStart() { Invoke("OnStart"); }
        void InvokeOnUpdate(float ts) { Invoke("OnUpdate", ts); }
        void InvokeOnDestroy() { Invoke("OnDestroy"); }

        Coral::ManagedObject&       ManagedObject() { return m_Instance; }
        const Coral::ManagedObject& ManagedObject() const { return m_Instance; }

        /// The instance's class, for skipping events it doesn't handle.
        /// Valid until the backend's Generation() changes, which can't
        /// happen while the instance lives: Unload() destroys it first.
        const ScriptClassInfo*      Class = nullptr;

      private:
        Coral::ManagedObject m_Instance;
    };
}; // namespace Vortex
