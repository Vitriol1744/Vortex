/*
 * Created by v1tr10l7 on 13.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Scene/Components.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/ScriptEngine.hpp>

export module Vortex.Script.ScriptSceneSystem;

import Vortex.Reflection.Reflection;
import Vortex.Reflection.ScriptClass;
import Vortex.Scene.SceneSystem;
import Vortex.Script.API.Host;
import Vortex.Script.ScriptBackend;
import Vortex.Script.ScriptBackendRegistry;
import Vortex.Script.ScriptFieldValue;

export namespace Vortex
{
    class ScriptSceneSystem final : public SceneSystem
    {
      public:
        inline static StringView StaticName = "ScriptSceneSystem";

        void OnRuntimeStart(Scene& scene) override
        {
            ScriptAPI::ResetInputState();
            for (auto entity : scene.Registry().view<ScriptComponent>())
            {
                auto& sc = scene.Registry().get<ScriptComponent>(entity);
                if (sc.ClassName.Empty()) continue;

                ScriptEngine::OnCreateEntity(u64(entity), sc);
                ScriptBackend* backend
                    = ScriptBackendRegistry::Find(sc.Backend);
                if (!backend || !backend->IsLoaded())
                {
                    VtCoreWarn("No backend `{}` for script `{}`", sc.Backend,
                               sc.ClassName);
                    continue;
                }


                ScriptHandle handle
                    = backend->Create(sc.ClassName, scene, entity);
                if (!handle)
                {
                    VtCoreWarn("Backend `{}` couldn't create `{}`", backend->Name(), sc.ClassName);
                    continue;
                }

                ApplyFields(*backend, handle,
                            sc); 
                m_Instances.PushBack({backend, handle});
            }
            Dispatch(ScriptEvent::eCreate, {});
            Dispatch(ScriptEvent::eStart, {});
        }
        void OnRuntimeUpdate(Scene&, Timestep ts) override
        {
            ScriptAPI::UpdateInputState();
            Dispatch(ScriptEvent::eUpdate, {.DeltaTime = (f32)ts.Seconds()});
        }

        void OnRuntimeStop(Scene&) override
        {
            Dispatch(ScriptEvent::eDestroy, {});
            for (auto& instance : m_Instances)
                instance.Backend->Destroy(instance.Handle);
            ScriptEngine::ClearScriptInstances();
            m_Instances.Clear();
        }

        // Sets the component's edited fields on a fresh instance, before
        // OnCreate. Overrides for fields that no longer exist, or whose
        // type changed, are skipped with a warning and stay in the
        // component, so fixing the script brings them back.
        static void ApplyFields(ScriptBackend& backend, ScriptHandle handle, const ScriptComponent& sc)
        {
            if (sc.Fields.Empty()) return;

            const ScriptClassInfo* info = backend.FindClass(sc.ClassName);
            if (!info) return;

            for (const auto& saved : sc.Fields)
            {
                const FieldInfo* field = info->FindField(saved.Name);
                if (!field)
                {
                    VtCoreWarn("Script `{}`: field `{}` no longer exists", sc.ClassName, saved.Name);
                    continue;
                }
                if (HasFlag(field->Flags, FieldFlags::eTransient)) continue;

                ScriptValue value = ToScriptValue(saved);
                if (KindOf(value) != field->Kind)
                {
                    VtCoreWarn("Script `{}`: field `{}` is now {}, saved value is {}", sc.ClassName, field->Name, ValueKindName(field->Kind), ValueKindName(KindOf(value)));
                    continue;
                }

                if (!backend.SetField(handle, *field, value))
                    VtCoreWarn("Script `{}`: backend `{}` refused field `{}`", sc.ClassName, backend.Name(), field->Name);
            }
        }

      private:
        struct Instance
        {
            ScriptBackend* Backend;
            ScriptHandle   Handle;
        };
        Vector<Instance> m_Instances; // per scene, not global

        void Dispatch(ScriptEvent event, const ScriptEventArgs& args)
        {
            switch (event)
            {
                case ScriptEvent::eUpdate:
                    return ScriptEngine::OnUpdateRuntime(args.DeltaTime);

                default:
                    VtCoreWarn("ScriptSceneSystem: ScriptEvent::{} not implemented", StringUtils::ToString(event));
            }

            for (auto& instance : m_Instances)
                instance.Backend->Dispatch(instance.Handle, event, args);
        }
    };
} // namespace Vortex
