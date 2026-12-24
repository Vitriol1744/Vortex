/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Script/ScriptEngine.cpp>

import Prism.String.StringUtils;

import Vortex.Reflection.FieldStorage;
import Vortex.Reflection.Reflection;
import Vortex.Reflection.ScriptClass;
import Vortex.Script.CoralBackend;
import Vortex.Script.ScriptBackend;

namespace Vortex
{
    namespace stdfs   = ::std::filesystem;
    namespace 
    {
        void MessageCallback(stdstr_view message, Coral::MessageLevel level)
        {
            switch (level)
            {
                case Coral::MessageLevel::Trace:
                    VtCoreTrace("Coral: {}", message);
                    break;
                case Coral::MessageLevel::Info:
                    VtCoreInfo("Coral: {}", message);
                    break;
                case Coral::MessageLevel::Warning:
                    VtCoreWarn("Coral: {}", message);
                    break;
                case Coral::MessageLevel::Error:
                    VtCoreError("Coral: {}", message);
                    break;

                default:
                    VtCoreError("Coral: Unknown log level, payload => {}",
                                message);
            }
        }

        void ExceptionCallback(stdstr_view inMessage)
        {
            VtCoreError("ScriptEngine: Unhandled native exception => {}",
                        inMessage);
        }
    }

    bool CoralScriptBackend::Initialize()
    {
        static bool wasInitialized = false;

        VtCoreAssertMsg(!m_IsRuntimeInitialized, "CoralScriptBackend: .NET runtime already initialized");
        if (wasInitialized)
        {
            VtCoreWarn("CoralBackend: .NET doesn't support being initialized, after being shutdown");
            return false;
        }

        VtCoreTrace("CoralBackend: Initializing...");

        // TODO(v1tr10l7): Configurable path?
        // TODO(v1tr10l7): Configurable config:
        // - app assembly path(s)
        // - core assembly path
        // Coral / runtime directory
        // Message filter
        // Hot reload on/off
        // Load context name
        // Assembly search paths
        Coral::HostSettings settings;
        settings.CoralDirectory
            = (stdfs::current_path() / "DotNet").string();
        settings.MessageCallback   = MessageCallback;
        settings.ExceptionCallback = ExceptionCallback;

        auto status                = m_HostInstance.Initialize(settings);
        if (status != Coral::CoralInitStatus::Success)
        {
            VtCoreError("CoralScriptBackend: Failed to initialize coral, error => {}",
                        StringUtils::ToString(status));
            return false;
        }

        return wasInitialized = m_IsRuntimeInitialized = true;
    }
    void CoralScriptBackend::Shutdown()
    {
        if (!m_IsRuntimeInitialized) return;
        VtCoreTrace("CoralBackend: Shutting down...");

        Unload();

        Coral::GC::Collect();
        Coral::GC::WaitForPendingFinalizers();
        m_HostInstance.Shutdown();
        m_IsRuntimeInitialized = false;
    }

    bool CoralScriptBackend::Load()
    {
        if (m_IsLoaded) return false;

        VtCoreTrace("CoralBackend: Loading Assembly...");
        m_LoadContext = m_HostInstance.CreateAssemblyLoadContext("VortexLoadContext");

        constexpr StringView coreAssemblyPath = "DotNet/Vortex-ScriptCore.dll";
        m_CoreAssembly = &m_LoadContext.LoadAssembly(coreAssemblyPath.Raw());
        m_AppAssembly = nullptr;
        if (stdfs::exists(stdfs::path(ScriptEngine::AppAssemblyPath().Raw())))
        {
            auto& app = m_LoadContext.LoadAssembly(ScriptEngine::AppAssemblyPath().Raw());
            if (app.GetLoadStatus() == Coral::AssemblyLoadStatus::Success)
                m_AppAssembly = &app;
            else 
                VtCoreErrorTag("Script", "Can't load the script assembly `{}`", ScriptEngine::AppAssemblyPath());
        }
        else VtCoreWarnTag("Script", "No script assembly at `{}` (not built yet?)", ScriptEngine::AppAssemblyPath());

        ++m_Generation;
        return m_IsLoaded = true;
    }

    void CoralScriptBackend::Unload()
    {
        if (!m_IsLoaded) return;

        m_HostInstance.UnloadAssemblyLoadContext(m_LoadContext);
        Coral::GC::Collect();
        Coral::GC::WaitForPendingFinalizers();

        m_LoadContext = {};
        m_CoreAssembly = nullptr;
        m_AppAssembly = nullptr;
        m_Classes.Clear();
        ++m_Generation;
        m_IsLoaded = false;
    }

    const Vector<ScriptClassInfo>& CoralScriptBackend::Classes() const
    {
        return m_Classes;
    }

    ScriptHandle CoralScriptBackend::Create(StringView className, Scene& scene, Entity entity)
    {
        VtCoreAssert(m_IsLoaded);
        VtCoreAssert(m_CoreAssembly);
        VtCoreAssert(m_AppAssembly);

        auto& scriptType = m_AppAssembly->GetLocalType(className.Raw());
        auto& actorType = m_CoreAssembly->GetLocalType("Vortex.Actor");
        if (!scriptType || !scriptType.IsSubclassOf(actorType))
        {
            VtCoreError("Class {} does not derive from Vortex.Actor",
                        className);
            return 0;
        }

        auto instance = CreateRef<ScriptInstance>(scriptType, u64(entity));

        auto handle = ++m_NextHandle;
        m_Instances[handle] = instance;

        return handle;
    }

    void CoralScriptBackend::Destroy(ScriptHandle handle)
    {
        auto it = m_Instances.Find(handle);
        if (it == m_Instances.end())
            return;

        it->Value->ManagedObject().Destroy();
        m_Instances.Erase(it);
    }

    void CoralScriptBackend::Dispatch(ScriptHandle handle, ScriptEvent event, const ScriptEventArgs& args)
    {
        auto it = m_Instances.Find(handle);
        if (it == m_Instances.end())
            return;

        switch (event)
        {
            case ScriptEvent::eCreate:
                it->Value->InvokeOnCreate();
                break;
            case ScriptEvent::eUpdate:
                it->Value->InvokeOnUpdate(args.DeltaTime);
                break;
            case ScriptEvent::eDestroy:
                it->Value->InvokeOnDestroy();
                break;

            default:
                break;
        }
    }

    bool CoralScriptBackend::Field(ScriptHandle handle, const FieldInfo& field, ScriptValue& out) const
    {
        auto it = m_Instances.Find(handle);
        if (it == m_Instances.end() || !it->Value || !it->Value->ManagedObject().IsValid())
            return false;
        ManagedFieldStorage storage(it->Value->ManagedObject());
        return Reflection::ReadValue(storage, field, out);
    }

    bool CoralScriptBackend::SetField(ScriptHandle handle, const FieldInfo& field, const ScriptValue& value)
    {
        auto it = m_Instances.Find(handle);
        if (it == m_Instances.end() || !it->Value || !it->Value->ManagedObject().IsValid())
            return false;

        ManagedFieldStorage storage(it->Value->ManagedObject());
        return Reflection::WriteValue(storage, field, value);
    }

    void CoralScriptBackend::BuildClasses()
    {
        if (!m_IsRuntimeInitialized || !m_IsLoaded) return;
        m_Classes.Clear();
        m_ClassesBuilt = true;
    }
} // namespace Vortex
