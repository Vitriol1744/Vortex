/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Core.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/Export.hpp>

import Prism.Containers.Span;
import Prism.Containers.Vector;
import Vortex.Script.ScriptBackendRegistry;

namespace Vortex::ScriptBackendRegistry
{
    namespace
    {
        // Function-local statics: usable from any static initializer (a
        // native script library registering itself), one copy per program.
        Vector<Scope<ScriptBackend>>& Backends()
        {
            static Vector<Scope<ScriptBackend>> s_Backends;
            return s_Backends;
        }
        /// Bumped when the set of backends changes.
        u64& Revision()
        {
            static u64 s_Revision = 0;
            return s_Revision;
        }

        Scope<ScriptBackend>* FindSlot(StringView name)
        {
            for (auto& backend : Backends())
                if (backend->Name() == name) return &backend;
            return nullptr;
        }

        /// Playing scenes hold handles into the backends' instances.
        bool CanRemove(StringView what)
        {
            if (Scene::PlayingCount() == 0) return true;
            VtCoreError("ScriptBackendRegistry: can't {} while {} scene(s) are playing",
                        what, Scene::PlayingCount());
            return false;
        }

        void Destroy(Scope<ScriptBackend>& backend)
        {
            if (backend->IsLoaded()) backend->Unload();
            backend->Shutdown();
            VtCoreTrace("ScriptBackendRegistry: removed `{}`", backend->Name());
            backend.Reset();
        }
    } // namespace

    ScriptBackend* Register(Scope<ScriptBackend> backend)
    {
        if (!backend)
        {
            VtCoreError("ScriptBackendRegistry: can't register a null backend");
            return nullptr;
        }
        StringView name = backend->Name();
        if (name.Empty())
        {
            VtCoreError("ScriptBackendRegistry: can't register a backend without a name");
            return nullptr;
        }

        auto& backends = Backends();
        if (auto* existing = FindSlot(name))
        {
            if (!CanRemove("replace a backend")) return nullptr;
            Destroy(*existing);
            backends.Erase(existing);
        }

        if (!backend->Initialize())
        {
            VtCoreError("ScriptBackendRegistry: `{}` failed to initialize",
                        name);
            return nullptr;
        }

        VtCoreTrace("ScriptBackendRegistry: registered `{}`", name);
        backends.PushBack(Move(backend));
        ++Revision();
        return backends[backends.Size() - 1].Raw();
    }

    bool Unregister(StringView name)
    {
        auto* slot = FindSlot(name);
        if (!slot || !CanRemove("unregister a backend")) return false;

        Destroy(*slot);
        Backends().Erase(slot);
        ++Revision();
        return true;
    }

    void Clear()
    {
        auto& backends = Backends();
        if (backends.Empty() || !CanRemove("clear backends")) return;

        while (!backends.Empty())
        {
            Destroy(backends[backends.Size() - 1]);
            backends.PopBack();
        }
        ++Revision();
    }

    ScriptBackend* Find(StringView name)
    {
        auto* slot = FindSlot(name);
        return slot ? slot->Raw() : nullptr;
    }

    Span<const Scope<ScriptBackend>> All()
    {
        auto& backends = Backends();
        return Span<const Scope<ScriptBackend>>(backends.begin(), backends.Size());
    }

    bool LoadAll()
    {
        bool allLoaded = true;
        for (auto& backend : Backends())
        {
            if (backend->IsLoaded()) continue;
            if (backend->Load()) continue;

            VtCoreError("ScriptBackendRegistry: backend `{}` failed to load",
                        backend->Name());
            allLoaded = false;
        }
        return allLoaded;
    }

    void UnloadAll()
    {
        if (!CanRemove("unload backends")) return;

        auto& backends = Backends();
        for (usize i = backends.Size(); i-- > 0;)
            if (backends[i]->IsLoaded()) backends[i]->Unload();
    }
    bool VT_SCRIPT_API ReloadAll()
    {
        if (!CanRemove("reload backends")) return false;
        bool allLoaded = true;

        for (auto& backend : Backends())
            if (!backend->Reload())
            {
                VtCoreError(
                    "ScriptBackendRegistry: backend `{}` failed to reload",
                    backend->Name());
                allLoaded = false;
            }

        return allLoaded;
    }

    u64 Generation()
    {
        // High half: the set of backends; low half: their own (re)loads. A
        // backend's generation only grows, so the result never repeats.
        u64 loads = 0;
        for (const auto& backend : Backends()) loads += backend->Generation();
        return (Revision() << 32) + loads;
    }
} // namespace Vortex::ScriptBackendRegistry
