/*
 * Created by v1tr10l7 on 11.09.2024.
 * Copyright (c) 2024-2024, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <entt/entt.hpp>
#include <nlohmann/json.hpp>

import Prism.Containers.Vector;
import Prism.Utility.Path;

#include <Vortex/Core/Export.hpp>
#include <Vortex/Core/Math/Matrix.hpp>
#include <Vortex/Core/Math/Quaternion.hpp>
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Core/Time.hpp>

#include <Vortex/Scene/Camera.hpp>
#include <Vortex/Scene/Export.hpp>
#include <Vortex/Serialization/Archive.hpp>

namespace Vortex
{
    class PhysicsScene;
    // Defined in Vortex.Scene.SceneSystem (attached to the global module).
    class SceneSystem;

    class VT_SCENE_API Scene : public RefCounted<Scene>
    {
      public:
        explicit Scene(StringView name = "Unnamed"_sv);
        ~Scene();

        Scene(const Scene&)            = delete;
        Scene& operator=(const Scene&) = delete;

        inline StringView Name() const { return m_Name; }
        inline void       SetName(StringView name) { m_Name = name; }

        class Actor       AddActor();
        /// Also removes the actor's children, like deleting a GameObject in
        /// Unity.
        void              RemoveActor(Actor actor);

        // Hierarchy -------------------------------------------------------
        // A child's TransformComponent is relative to its parent; use
        // WorldTransform for where it actually is.

        /// Makes `child` the last child of `parent`, or a root when `parent`
        /// is null. With `keepWorldTransform` the child stays where it is on
        /// screen (its local transform is recomputed), as when dragging in
        /// Unity's hierarchy. False, and nothing changes, when it would make
        /// a cycle (parenting an actor to itself or to one of its children).
        bool              SetParent(entt::entity child, entt::entity parent,
                                    bool keepWorldTransform = true);
        /// entt::null for a root.
        entt::entity      Parent(entt::entity actor) const;
        /// In hierarchy order; empty for an actor without children.
        const Vector<entt::entity>& Children(entt::entity actor) const;
        /// Whether `ancestor` is `actor`'s parent, grandparent...
        bool              IsDescendantOf(entt::entity actor, entt::entity ancestor) const;
        /// Actors without a parent, in a stable order (creation order, which
        /// is file order after loading).
        Vector<entt::entity> RootActors() const;
        /// The actor's TransformComponent combined with its ancestors'.
        Mat4              WorldTransform(entt::entity actor) const;

        /// Play: creates the physics world and the script instances.
        void              OnRuntimeStart();
        /// Simulate: physics only, no scripts.
        void              OnSimulationStart();
        /// Ends Play or Simulate: destroys script instances and physics.
        void              OnRuntimeStop();

        /// Edit time: animations only.
        void              Update(Timestep ts);
        /// Play: scripts, then physics, then animations.
        void              UpdateRuntime(Timestep ts);
        /// Simulate: physics, then animations.
        void              UpdateSimulation(Timestep ts);
        /// Advances every AnimationComponent and computes its pose.
        void              UpdateAnimations(Timestep ts);

        /// A colored quad gameplay draws this frame (Renderer2D.DrawQuads
        /// from C#). Every view renders them with the sprites.
        struct SubmittedQuad
        {
            Mat4       Transform;
            Math::Vec4 Color;
        };
        /// Adds a quad to this frame's; they're cleared before the next
        /// runtime update, so gameplay resubmits what it wants each frame.
        inline void SubmitQuad(const Mat4& transform, const Math::Vec4& color)
        {
            m_SubmittedQuads.PushBack({transform, color});
        }
        inline const Vector<SubmittedQuad>& SubmittedQuads() const
        {
            return m_SubmittedQuads;
        }

        /// The physics world while the scene runs, null otherwise.
        inline PhysicsScene* Physics() const { return m_Physics; }

        /// The actor whose CameraComponent the game renders through: the
        /// first one marked Primary that has a TransformComponent.
        /// entt::null when the scene has none.
        entt::entity      PrimaryCameraActor() const;
        /// That actor's camera, updated for a viewport of `aspect`
        /// (width / height); null when the scene has no primary camera.
        Camera*           PrimaryCamera(f32 aspect);

        inline Camera&    MainCamera() { return *m_MainCamera; }
        inline void SetMainCamera(Camera& camera) { m_MainCamera = &camera; }

        inline entt::registry&       Registry() { return m_Registry; }
        inline const entt::registry& Registry() const { return m_Registry; }

        SceneSystem* FindSystem(StringView name);
        template <typename T>
        T* FindSystem() { return static_cast<T*>(FindSystem(T::StaticName)); }

        void                         Serialize(ArchiveWriter& writer) const;
        bool                         Deserialize(ArchiveReader& reader);

        inline static ::Ref<Scene>   Active() { return s_Active; }
        inline static void SwitchTo(::Ref<Scene> scene) { s_Active = scene; }

        inline static usize PlayingCount() { return s_PlayingCount; }

      private:
        String                     m_Name       = "Unnamed";
        Camera*                    m_MainCamera = nullptr;
        entt::registry             m_Registry;
        PhysicsScene*              m_Physics    = nullptr;
        bool                       m_ScriptsRunning = false;
        Vector<SubmittedQuad>      m_SubmittedQuads;

        struct ActiveSystem
        {
            String Name{};
            Scope<SceneSystem> System;
        };
        Vector<ActiveSystem> m_Systems;
        bool m_IsPlaying = false;

        void                       StartSystems();
        void                       StartPhysics();

        void                       StopSystems();
        void                       StopPhysics();

        inline static ::Ref<Scene> s_Active = nullptr;
        inline static usize   s_PlayingCount = 0;
    };
}; // namespace Vortex
