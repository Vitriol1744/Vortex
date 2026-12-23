/*
 * Created by v1tr10l7 on 11.09.2024.
 * Copyright (c) 2024-2024, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <ranges>

#include <Vortex/Core/Profiler.hpp>
#include <Vortex/Filesystem/Filesystem.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Scene/FirstPerson.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Serialization/JsonArchive.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>

import Prism.Algorithm.Sort;
import Prism.Containers.UnorderedMap;
import Vortex.Physics;
import Vortex.Scene.SceneSystem;


namespace Vortex
{
    Scene::Scene(StringView name)
            : m_Name(name)
    {
    }

    Actor Scene::AddActor()
    {
        Actor actor = Actor(m_Registry.create(), *this);

        return actor;
    }

    void Scene::RemoveActor(Actor actor)
    {
        entt::entity entity = actor;
        if (!m_Registry.valid(entity)) return;
        // Children first (copied: removing one edits the list).
        if (auto* relationship = m_Registry.try_get<RelationshipComponent>(entity))
        {
            Vector<entt::entity> children = relationship->Children;
            for (auto child : children) RemoveActor(Actor(child, *this));
        }
        SetParent(entity, entt::null, false);
        m_Registry.destroy(entity);
    }

    bool Scene::SetParent(entt::entity child, entt::entity parent,
                          bool keepWorldTransform)
    {
        if (!m_Registry.valid(child)) return false;
        if (parent != entt::null
            && (!m_Registry.valid(parent) || parent == child
                || IsDescendantOf(parent, child)))
            return false;
        entt::entity current = Parent(child);
        if (current == parent) return true;

        Mat4 world = WorldTransform(child);

        if (current != entt::null)
        {
            auto& siblings = m_Registry.get<RelationshipComponent>(current).Children;
            for (usize i = 0; i < siblings.Size(); ++i)
                if (siblings[i] == child)
                {
                    siblings.Erase(siblings.begin() + i);
                    break;
                }
        }
        m_Registry.get_or_emplace<RelationshipComponent>(child).Parent = parent;
        if (parent != entt::null)
            m_Registry.get_or_emplace<RelationshipComponent>(parent).Children.PushBack(child);

        auto* transform = m_Registry.try_get<TransformComponent>(child);
        if (keepWorldTransform && transform)
        {
            Mat4 local = parent == entt::null
                           ? world
                           : glm::inverse(WorldTransform(parent)) * world;
            Math::Vec3 translation, scale, skew;
            Math::Vec4 perspective;
            Quat       rotation;
            if (glm::decompose(local, scale, rotation, translation, skew, perspective))
            {
                transform->Translation = translation;
                transform->Rotation    = rotation;
                transform->Scale       = scale;
            }
        }
        return true;
    }

    entt::entity Scene::Parent(entt::entity actor) const
    {
        const auto* relationship = m_Registry.try_get<RelationshipComponent>(actor);
        return relationship ? relationship->Parent : entt::null;
    }

    const Vector<entt::entity>& Scene::Children(entt::entity actor) const
    {
        static const Vector<entt::entity> kNone;
        const auto* relationship = m_Registry.try_get<RelationshipComponent>(actor);
        return relationship ? relationship->Children : kNone;
    }

    bool Scene::IsDescendantOf(entt::entity actor, entt::entity ancestor) const
    {
        for (entt::entity parent = Parent(actor); parent != entt::null;
             parent              = Parent(parent))
            if (parent == ancestor) return true;
        return false;
    }

    Vector<entt::entity> Scene::RootActors() const
    {
        Vector<entt::entity> roots;
        for (auto entity : m_Registry.view<entt::entity>())
            if (Parent(entity) == entt::null) roots.PushBack(entity);
        // entt iterates newest first; sort for an order that survives a
        // save and load (entities are created in file order).
        Prism::Sort(roots.begin(), roots.end(),
                    [](entt::entity a, entt::entity b)
                    { return entt::to_entity(a) < entt::to_entity(b); });
        return roots;
    }

    Mat4 Scene::WorldTransform(entt::entity actor) const
    {
        const auto* transform = m_Registry.try_get<TransformComponent>(actor);
        Mat4        local     = transform ? Mat4(*transform) : Mat4(1.0f);
        entt::entity parent   = Parent(actor);
        return parent == entt::null ? local : WorldTransform(parent) * local;
    }

    Scene::~Scene()
    {
        StopSystems();
        StopPhysics();
    }

    void Scene::OnSimulationStart() { StartPhysics(); }


    void Scene::OnRuntimeStart()
    {
        // Bodies exist before scripts' OnCreate, so they can push them.
        if (m_IsPlaying) OnRuntimeStop();

        StartPhysics();
        StartSystems();
    }
    void Scene::OnRuntimeStop()
    {
        m_SubmittedQuads.Clear();
        FirstPerson::Stop(*this);

        StopSystems();
        StopPhysics();
    }


    void Scene::UpdateAnimations(Timestep ts)
    {
        VtProfileFunction();
        auto view = m_Registry.view<AnimationComponent, MeshComponent>();
        for (auto entity : view)
        {
            auto& animation = view.get<AnimationComponent>(entity);
            auto& mesh      = view.get<MeshComponent>(entity).Mesh;
            if (!mesh || !mesh->IsSkinned())
            {
                animation.Pose.Clear();
                continue;
            }

            const auto& clips = mesh->Animations();
            if (clips.Empty() || animation.Clip >= clips.Size())
            {
                Animation::BindPose(mesh->Skeleton(), animation.Pose);
                continue;
            }
            const auto& clip = clips[animation.Clip];
            if (animation.Playing)
            {
                animation.Time += static_cast<f32>(ts.Seconds()) * animation.Speed;
                f32 duration = clip.DurationSeconds();
                if (duration > 0.0f && animation.Time > duration)
                    animation.Time -= duration * static_cast<i32>(animation.Time / duration);
            }
            Animation::Evaluate(mesh->Skeleton(), clip, animation.Time, animation.Pose);
        }
    }

    entt::entity Scene::PrimaryCameraActor() const
    {
        for (auto entity : m_Registry.view<CameraComponent, TransformComponent>())
            if (m_Registry.get<CameraComponent>(entity).Primary) return entity;
        return entt::null;
    }

    Camera* Scene::PrimaryCamera(f32 aspect)
    {
        entt::entity actor = PrimaryCameraActor();
        if (actor == entt::null) return nullptr;
        auto& camera = m_Registry.get<CameraComponent>(actor);
        if (Parent(actor) == entt::null)
        {
            camera.UpdateCamera(m_Registry.get<TransformComponent>(actor), aspect);
            return &camera.Camera;
        }
        // A child camera looks from where its parents put it.
        TransformComponent world;
        Math::Vec3         skew;
        Math::Vec4         perspective;
        glm::decompose(WorldTransform(actor), world.Scale, world.Rotation,
                       world.Translation, skew, perspective);
        camera.UpdateCamera(world, aspect);
        return &camera.Camera;
    }

    void Scene::Update(Timestep ts) { UpdateAnimations(ts); }

    void Scene::UpdateRuntime(Timestep ts)
    {
        VtProfileFunction();
        f32 deltaTime = static_cast<f32>(ts.Seconds());
        // Last frame's quads; scripts submit this frame's below.
        m_SubmittedQuads.Clear();
        if (m_IsPlaying)
            for (auto& active : m_Systems)
                active.System->OnRuntimeUpdate(*this, ts);
        FirstPerson::Update(*this, deltaTime);
        if (m_Physics) m_Physics->Simulate(deltaTime);
        // After physics, so the camera and gun follow where the body ended.
        FirstPerson::LateUpdate(*this, deltaTime);
        UpdateAnimations(ts);
    }

    void Scene::UpdateSimulation(Timestep ts)
    {
        VtProfileFunction();
        if (m_Physics) m_Physics->Simulate(static_cast<f32>(ts.Seconds()));
        UpdateAnimations(ts);
    }

    SceneSystem* Scene::FindSystem(StringView name)
    {
        for (auto& active : m_Systems)
            if (active.Name == name) return active.System.Raw();
        return nullptr;
    }

    void Scene::Serialize(ArchiveWriter& archive) const
    {
        archive.Write("sceneName", m_Name.View());

        // Depth-first from the roots: a parent comes before its children,
        // and siblings keep their order. "id" is the actor's index in this
        // file; "parent" refers to it.
        Vector<entt::entity> order;
        Vector<entt::entity> stack = RootActors();
        Prism::Sort(stack.begin(), stack.end(),
                    [](entt::entity a, entt::entity b)
                    { return entt::to_entity(a) > entt::to_entity(b); });
        while (!stack.Empty())
        {
            entt::entity entity = stack.Back();
            stack.PopBack();
            order.PushBack(entity);
            const auto& children = Children(entity);
            for (usize i = children.Size(); i-- > 0;) stack.PushBack(children[i]);
        }
        UnorderedMap<u32, u64> ids;
        for (usize i = 0; i < order.Size(); ++i) ids[entt::to_integral(order[i])] = i;

        archive.BeginArray("entities", 0);
        for (const auto entity : order)
        {
            Actor actor(entity, const_cast<Scene&>(*this));
            archive.BeginObject("");
            archive.Write("id", ids[entt::to_integral(entity)]);
            if (entt::entity parent = Parent(entity); parent != entt::null)
                archive.Write("parent", ids[entt::to_integral(parent)]);

            archive.BeginObject("components");
            if (actor.HasComponent<TagComponent>())
                SerializeValue(archive, "tagComponent",
                               actor.GetComponent<TagComponent>());
            if (actor.HasComponent<TransformComponent>())
                SerializeValue(archive, "transformComponent",
                               actor.GetComponent<TransformComponent>());
            if (actor.HasComponent<CameraComponent>())
                SerializeValue(archive, "cameraComponent",
                               actor.GetComponent<CameraComponent>());
            if (actor.HasComponent<SpriteComponent>())
                SerializeValue(archive, "spriteComponent",
                               actor.GetComponent<SpriteComponent>());
            if (actor.HasComponent<MeshComponent>())
                SerializeValue(archive, "meshComponent",
                               actor.GetComponent<MeshComponent>());
            if (actor.HasComponent<AnimationComponent>())
                SerializeValue(archive, "animationComponent",
                               actor.GetComponent<AnimationComponent>());
            if (actor.HasComponent<ScriptComponent>())
                SerializeValue(archive, "scriptComponent",
                               actor.GetComponent<ScriptComponent>());
            if (actor.HasComponent<RigidBodyComponent>())
                SerializeValue(archive, "rigidBodyComponent",
                               actor.GetComponent<RigidBodyComponent>());
            if (actor.HasComponent<BoxColliderComponent>())
                SerializeValue(archive, "boxColliderComponent",
                               actor.GetComponent<BoxColliderComponent>());
            if (actor.HasComponent<SphereColliderComponent>())
                SerializeValue(archive, "sphereColliderComponent",
                               actor.GetComponent<SphereColliderComponent>());
            if (actor.HasComponent<CapsuleColliderComponent>())
                SerializeValue(archive, "capsuleColliderComponent",
                               actor.GetComponent<CapsuleColliderComponent>());
            if (actor.HasComponent<MeshColliderComponent>())
                SerializeValue(archive, "meshColliderComponent",
                               actor.GetComponent<MeshColliderComponent>());
            if (actor.HasComponent<SkyComponent>())
                SerializeValue(archive, "skyComponent",
                               actor.GetComponent<SkyComponent>());

            archive.EndObject();
            archive.EndObject();
        }
        archive.EndArray();
    }
    bool Scene::Deserialize(ArchiveReader& reader)
    {
        m_Registry.clear();
        reader.Read("sceneName", m_Name);
        VtCoreTrace("scene Name => {}", m_Name);

        usize entityCount = 0;
        if (!reader.BeginArray("entities", entityCount)) return false;
        VtCoreTrace("Deserializing {} entities", entityCount);

        // Parents are linked once every actor exists (file order, so
        // siblings keep their order). Files from before the hierarchy have
        // no "parent" (and the same placeholder "id" everywhere).
        struct PendingParent
        {
            entt::entity Child;
            u64          ParentID;
        };
        UnorderedMap<u64, entt::entity> byID;
        Vector<PendingParent>           parents;

        for (usize i = 0; i < entityCount; ++i)
        {
            if (!reader.BeginObject("")) continue;

            Actor actor = AddActor();

            u64   id    = 0;
            if (reader.Read("id", id)) byID[id] = actor;
            u64 parentID = 0;
            if (reader.Read("parent", parentID)) parents.PushBack({actor, parentID});

            if (reader.BeginObject("components"))
            {
                TagComponent tag;
                if (DeserializeValue(reader, "tagComponent", tag))
                {
                    VtCoreInfo("Tag: {}", tag.Name);
                    actor.AddComponent<TagComponent>(tag);
                }

                TransformComponent transform;
                if (DeserializeValue(reader, "transformComponent", transform))
                {
                    actor.AddComponent<TransformComponent>(transform);
                }

                CameraComponent camera;
                if (DeserializeValue(reader, "cameraComponent", camera))
                    actor.AddComponent<CameraComponent>(camera);

                SpriteComponent sprite;
                if (DeserializeValue(reader, "spriteComponent", sprite))
                    actor.AddComponent<SpriteComponent>(sprite);

                MeshComponent mesh;
                if (DeserializeValue(reader, "meshComponent", mesh))
                    actor.AddComponent<MeshComponent>(mesh);

                AnimationComponent animation;
                if (DeserializeValue(reader, "animationComponent", animation))
                    actor.AddComponent<AnimationComponent>(animation);

                ScriptComponent script;
                if (DeserializeValue(reader, "scriptComponent", script))
                    actor.AddComponent<ScriptComponent>(script);

                RigidBodyComponent rigidBody;
                if (DeserializeValue(reader, "rigidBodyComponent", rigidBody))
                    actor.AddComponent<RigidBodyComponent>(rigidBody);

                BoxColliderComponent box;
                if (DeserializeValue(reader, "boxColliderComponent", box))
                    actor.AddComponent<BoxColliderComponent>(box);

                SphereColliderComponent sphere;
                if (DeserializeValue(reader, "sphereColliderComponent", sphere))
                    actor.AddComponent<SphereColliderComponent>(sphere);

                CapsuleColliderComponent capsule;
                if (DeserializeValue(reader, "capsuleColliderComponent", capsule))
                    actor.AddComponent<CapsuleColliderComponent>(capsule);

                MeshColliderComponent meshCollider;
                if (DeserializeValue(reader, "meshColliderComponent", meshCollider))
                    actor.AddComponent<MeshColliderComponent>(meshCollider);

                SkyComponent sky;
                if (DeserializeValue(reader, "skyComponent", sky))
                    actor.AddComponent<SkyComponent>(sky);

                reader.EndObject(); // "components"
            }

            reader.EndObject(); // Entity object
        }

        reader.EndArray(); // "entities"

        for (const auto& pending : parents)
        {
            auto it = byID.Find(pending.ParentID);
            if (it == byID.end() || !SetParent(pending.Child, it->Value, false))
                VtCoreWarn("Scene '{}': actor parent {} doesn't exist; kept as a root",
                           m_Name, pending.ParentID);
        }
        return true;
    }

    void Scene::StartSystems()
    {
        m_IsPlaying = true;
        ++s_PlayingCount;

        auto entries = SceneSystemRegistry::All();
        m_Systems.Reserve(entries.Size());
        for (const auto& entry : entries)
        {
            Scope<SceneSystem> system = entry.Create();
            if (!system)
            {
                VtCoreWarn("Scene `{}`: system `{}` failed to create", m_Name, entry.Name);
                continue;
            }
            m_Systems.PushBack({entry.Name, Move(system)});
        }

        for (auto& active : m_Systems) active.System->OnRuntimeStart(*this);
    }
    void Scene::StartPhysics()
    {
        StopPhysics();
        if (!PhysicsEngine::IsInitialized()) return;
        m_Physics = new PhysicsScene(*this);
    }

    void Scene::StopSystems()
    {
        if (!m_IsPlaying) return;

        for (usize i = m_Systems.Size(); i-- > 0; )
            m_Systems[i].System->OnRuntimeStop(*this);
        while (!m_Systems.Empty()) m_Systems.PopBack();

        m_IsPlaying = false;
        --s_PlayingCount;
    }
    void Scene::StopPhysics()
    {
        delete m_Physics;
        m_Physics = nullptr;
    }
} // namespace Vortex
