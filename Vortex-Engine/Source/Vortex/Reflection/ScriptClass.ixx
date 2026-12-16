/*
 * Created by v1tr10l7 on 11.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Reflection.ScriptClass;

import Prism.Containers.Vector;
import Prism.String.String;
import Prism.String.StringView;
import Vortex.Reflection.Reflection;

/*
 * What a script class looks like to the engine, whatever language it's
 * written in. Lives in Vortex-Script, not Reflection: events, instances and
 * component behaviour are scripting concepts.
 */
export extern "C++"
{
    namespace Vortex
    {
        /// Opaque per-backend instance id; 0 = none.
        using ScriptHandle = u64;

        /// Lifecycle hooks, matching the virtuals on the C# `Script` class
        /// and its LifecycleFlags bit order (csharp-attributes.md, section 7).
        enum class ScriptEvent : u16
        {
            eCreate,
            eStart,
            eUpdate,
            eFixedUpdate,
            eLateUpdate,
            eEnable,
            eDisable,
            eDestroy,
            eCollision,
            eTrigger,
            // Engine-side only (no C# attribute flag needed: always cheap).
            eBeforeReload,
            eAfterReload,
            eCount,
        };
        static_assert(static_cast<u32>(ScriptEvent::eCount) <= 32,
                      "HandledEvents is a 32-bit mask");

        constexpr u32 EventBit(ScriptEvent event) { return 1u << static_cast<u32>(event); }

        struct ScriptEventArgs
        {
            f32      DeltaTime = 0.0f;
            /// The other actor of a collision or trigger.
            ActorRef Other{};
        };

        /// A public method other scripts and blueprints can call
        /// ([ScriptCallable] in C#, a graph function in a blueprint).
        struct ScriptMethodInfo
        {
            String            Name{};
            ValueKind         Return = ValueKind::eNone;
            Vector<ParamInfo> Params;
            /// [ContextMenu("Label")]: shown in the inspector's menu, runs in
            /// edit mode too. Empty = not in the menu.
            String            ContextMenuLabel{};
            String            Tooltip{};
        };

        enum class ScriptClassFlags : u32
        {
            eNone            = 0,
            /// Can't be attached (abstract base classes).
            eAbstract        = 1 << 0,
            /// [DisallowMultiple]
            eDisallowMultiple = 1 << 1,
            /// [ExecuteInEditor]: gets Update in edit mode too.
            eExecuteInEditor = 1 << 2,
            /// Not listed in the "Add Script" menu.
            eHidden          = 1 << 3,
        };
        constexpr ScriptClassFlags operator|(ScriptClassFlags a, ScriptClassFlags b)
        {
            return static_cast<ScriptClassFlags>(static_cast<u32>(a) | static_cast<u32>(b));
        }
        constexpr bool HasFlag(ScriptClassFlags set, ScriptClassFlags flag)
        {
            return (static_cast<u32>(set) & static_cast<u32>(flag)) != 0;
        }

        /// A script class as a backend reports it after each load. Plain
        /// data: built once per load from the backend's own metadata (C#
        /// attributes, native registration, blueprint asset); the engine never
        /// asks the language runtime again until the next load.
        struct ScriptClassInfo
        {
            // Identity ----------------------------------------------------------
            /// "Gameplay.PlayerController"; for blueprints, the asset's class name.
            String           FullName{};
            /// FullName split at the last dot.
            String           Namespace{};
            String           Name{};
            /// Parent script class, or the backend's root ("Vortex.Script").
            String           BaseName{};
            /// The backend that owns it ("csharp", "native", "blueprint").
            String           Backend{};
            /// Blueprints: the asset, so renames and moves keep resolving.
            AssetRef         Asset{};
            /// Source file for "Open in IDE" / the graph editor. May be empty.
            String           SourcePath{};

            // Data and behaviour ------------------------------------------------
            /// Public, serializable fields in declaration order (inherited
            /// script fields first). The root class's own fields are excluded.
            Vector<FieldInfo>        Fields;
            Vector<ScriptMethodInfo> Methods;
            /// EventBit() per lifecycle method the class overrides. The
            /// scheduler only dispatches those: a script without OnUpdate
            /// costs nothing per frame.
            u32                      HandledEvents = 0;

            // Component behaviour (C# section 4 attributes) ------------------
            ScriptClassFlags         Flags = ScriptClassFlags::eNone;
            /// [ExecutionOrder]: lower runs first; ties by actor.
            i32                      ExecutionOrder = 0;
            /// [RequireComponent]: engine component names ("RigidBodyComponent")
            /// or script class names, added with the script in the editor.
            Vector<String>           RequiredComponents;
            /// [ComponentMenu("Path/Name")]; empty = Namespace/Name.
            String                   MenuPath{};
            /// [Icon]
            String                   IconPath{};

            // Helpers -----------------------------------------------------------
            bool Handles(ScriptEvent event) const { return HandledEvents & EventBit(event); }
            bool IsAttachable() const
            {
                return !HasFlag(Flags, ScriptClassFlags::eAbstract);
            }

            /// By current name or a [FormerlySerializedAs] name.
            const FieldInfo* FindField(StringView name) const
            {
                for (const auto& field : Fields)
                    if (field.Name == name) return &field;
                for (const auto& field : Fields)
                    if (field.Matches(name)) return &field;
                return nullptr;
            }
            const ScriptMethodInfo* FindMethod(StringView name) const
            {
                for (const auto& method : Methods)
                    if (method.Name == name) return &method;
                return nullptr;
            }
        };
    } // namespace Vortex
}
