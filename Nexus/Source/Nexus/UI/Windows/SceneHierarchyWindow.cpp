/*
 * Created by v1tr10l7 on 15.09.2024.
 * Copyright (c) 2024-2024, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Nexus/UI/Windows/SceneHierarchyWindow.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Window/Window.hpp>
#include <Nexus/EditorContext.hpp>

#include <imgui_internal.h>

import Nexus.Inspector;
import Nexus.UI.Windows.BlueprintEditorWindow;

namespace Vortex::Editor
{
    namespace
    {
        bool DrawVec3Control(StringView label, Math::Vec3& values,
                             f32 resetValue = 0.0f, f32 columnWidth = 100.0f)
        {
            ImGui::PushID(label.Raw());

            ImGui::Columns(2);
            ImGui::SetColumnWidth(0, columnWidth);
            ImGui::Text("%s", label.Raw());
            ImGui::NextColumn();

            ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

            bool modified   = false;

            f32  lineHeight = GImGui->Font->LegacySize
                           + GImGui->Style.FramePadding.y * 2.0f;
            ImVec2 buttonSize = {lineHeight + 3.0f, lineHeight};

            ImGui::PushStyleColor(ImGuiCol_Button,
                                  ImVec4(0.49f, 0.01f, 0.05f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                  ImVec4(0.9f, 0.2f, 0.2f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                  ImVec4(0.8f, 0.1f, 0.15f, 1.0f));

            if (ImGui::Button("X", buttonSize)) values.x = resetValue;
            ImGui::PopStyleColor(3);
            ImGui::SameLine();
            modified |= ImGui::DragFloat("##X", &values.x, 0.1f);
            ImGui::PopItemWidth();
            ImGui::SameLine();

            ImGui::PushStyleColor(ImGuiCol_Button,
                                  ImVec4(0.003f, 0.32f, 0.04f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                  ImVec4(0.3f, 0.8f, 0.3f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                  ImVec4(0.2f, 0.7f, 0.2f, 1.0f));
            if (ImGui::Button("Y", buttonSize)) values.y = resetValue;
            ImGui::PopStyleColor(3);
            ImGui::SameLine();
            modified |= ImGui::DragFloat("##Y", &values.y, 0.1f);
            ImGui::PopItemWidth();
            ImGui::SameLine();

            ImGui::PushStyleColor(ImGuiCol_Button,
                                  ImVec4(0.01f, 0.23f, 0.5f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                  ImVec4(0.2f, 0.35f, 0.9f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                  ImVec4(0.1f, 0.25f, 0.8f, 1.0f));
            if (ImGui::Button("Z", buttonSize)) values.z = resetValue;

            ImGui::PopStyleColor(3);
            ImGui::SameLine();
            modified |= ImGui::DragFloat("##Z", &values.z, 0.1f);

            ImGui::PopItemWidth();
            ImGui::PopStyleVar();

            ImGui::Columns(1);
            ImGui::PopID();
            return modified;
        }

        template <typename T>
        void DrawComponent(Actor& entity, EditorContext& context)
        {
            static_assert(false);
        }

        template <>
        void DrawComponent<TagComponent>(Actor& entity, EditorContext& context)
        {
            auto& tagComponent = entity.GetComponent<TagComponent>();

            char  buffer[256];
            Memory::Fill(buffer, 0, 256);
            Memory::Copy(buffer, tagComponent.Name.Raw(),
                         tagComponent.Name.Size());

            if (ImGui::InputText("Tag", buffer, 255)) tagComponent = buffer;
        }

        template <>
        void DrawComponent<TransformComponent>(Actor& entity, EditorContext& context)
        {
            auto& transformComponent
                = entity.GetComponent<TransformComponent>();

            if (context.ActiveScene().Parent(entity) != entt::null)
                ImGui::TextDisabled("Relative to the parent");
            DrawVec3Control("Translation", transformComponent.Translation);
            DrawVec3Control("Scale", transformComponent.Scale);
            Math::Vec3 rotation
                = glm::degrees(glm::eulerAngles(transformComponent.Rotation));
            if (DrawVec3Control("Rotation", rotation))
                transformComponent.Rotation = glm::radians(rotation);
        }

        template <>
        void DrawComponent<CameraComponent>(Actor& entity, EditorContext& context)
        {
            auto& cc = entity.GetComponent<CameraComponent>();

            ImGui::Checkbox("Primary", &cc.Primary);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The game view renders through the first primary camera.");

            const char* projectionTypes[] = {"Orthographic", "Perspective"};
            int         projection        = static_cast<int>(ToUnderlying(cc.Projection));
            if (ImGui::Combo("Projection", &projection, projectionTypes, 2))
                cc.Projection = static_cast<ProjectionType>(projection);

            if (cc.Projection == ProjectionType::ePerspective)
            {
                ImGui::DragFloat("Field of View", &cc.FieldOfView, 0.25f, 1.0f, 179.0f, "%.1f deg");
                ImGui::DragFloat("Near", &cc.PerspectiveNear, 0.01f, 0.001f, cc.PerspectiveFar);
                ImGui::DragFloat("Far", &cc.PerspectiveFar, 1.0f, cc.PerspectiveNear, 100000.0f);
            }
            else
            {
                ImGui::DragFloat("Size", &cc.OrthographicSize, 0.1f, 0.01f, 10000.0f);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("World units from the bottom to the top of the view.");
                ImGui::DragFloat("Near", &cc.OrthographicNear, 0.1f, -100000.0f, cc.OrthographicFar);
                ImGui::DragFloat("Far", &cc.OrthographicFar, 0.1f, cc.OrthographicNear, 100000.0f);
            }

            ImGui::Checkbox("Fixed Aspect Ratio", &cc.FixedAspectRatio);
            if (cc.FixedAspectRatio)
                ImGui::DragFloat("Aspect Ratio", &cc.AspectRatio, 0.01f, 0.1f, 10.0f);
        }

        template <>
        void DrawComponent<SpriteComponent>(Actor& entity, EditorContext& context)
        {
            auto& spriteComponent = entity.GetComponent<SpriteComponent>();
            ImGui::ColorEdit4("Color", glm::value_ptr(spriteComponent.Color));
        }
        template <>
        void DrawComponent<MeshComponent>(Actor& entity, EditorContext& context)
        {
            Inspector::MeshComponentPanel(entity, entity.GetComponent<MeshComponent>(),
                                          context);
        }

        template <>
        void DrawComponent<AnimationComponent>(Actor& entity, EditorContext& context)
        {
            auto& animation = entity.GetComponent<AnimationComponent>();
            const Vector<AnimationClip>* clips = nullptr;
            if (entity.HasComponent<MeshComponent>()
                && entity.GetComponent<MeshComponent>().Mesh)
                clips = &entity.GetComponent<MeshComponent>().Mesh->Animations();

            if (!clips || clips->Empty())
            {
                ImGui::TextDisabled("The mesh has no animations");
                return;
            }
            if (animation.Clip >= clips->Size()) animation.Clip = 0;

            auto clipName = [&](u32 index)
            {
                const auto& name = (*clips)[index].Name;
                return name.Empty() ? String("Unnamed clip") : name;
            };
            if (ImGui::BeginCombo("Clip", clipName(animation.Clip).Raw()))
            {
                for (u32 index = 0; index < clips->Size(); ++index)
                {
                    bool selected = index == animation.Clip;
                    ImGui::PushID(static_cast<int>(index));
                    if (ImGui::Selectable(clipName(index).Raw(), selected))
                    {
                        animation.Clip = index;
                        animation.Time = 0.0f;
                    }
                    if (selected) ImGui::SetItemDefaultFocus();
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            ImGui::Checkbox("Playing", &animation.Playing);
            ImGui::DragFloat("Speed", &animation.Speed, 0.01f, -4.0f, 4.0f);
            f32 duration = (*clips)[animation.Clip].DurationSeconds();
            ImGui::SliderFloat("Time", &animation.Time, 0.0f,
                               duration > 0.0f ? duration : 1.0f, "%.2f s");
        }

        void DrawColliderMaterial(ColliderMaterial& material)
        {
            ImGui::DragFloat("Friction", &material.Friction, 0.01f, 0.0f, 2.0f);
            ImGui::DragFloat("Restitution", &material.Restitution, 0.01f, 0.0f, 1.0f);
        }

        template <>
        void DrawComponent<RigidBodyComponent>(Actor& entity, EditorContext& context)
        {
            using BodyType = RigidBodyComponent::BodyType;
            auto&                 rb      = entity.GetComponent<RigidBodyComponent>();
            constexpr const char* kTypes[] = {"Static", "Dynamic", "Kinematic"};
            int                   type    = static_cast<int>(rb.Type);
            if (ImGui::Combo("Type", &type, kTypes, IM_ARRAYSIZE(kTypes)))
                rb.Type = static_cast<BodyType>(type);

            if (rb.Type != BodyType::eDynamic) return;
            ImGui::DragFloat("Mass", &rb.Mass, 0.05f, 0.001f, 10000.0f);
            ImGui::DragFloat("Linear Damping", &rb.LinearDamping, 0.01f, 0.0f, 100.0f);
            ImGui::DragFloat("Angular Damping", &rb.AngularDamping, 0.01f, 0.0f, 100.0f);
            ImGui::Checkbox("Disable Gravity", &rb.DisableGravity);
            ImGui::Checkbox("Lock Rotation", &rb.LockRotation);
        }

        template <>
        void DrawComponent<BoxColliderComponent>(Actor& entity, EditorContext& context)
        {
            auto& box = entity.GetComponent<BoxColliderComponent>();
            DrawVec3Control("Half Extents", box.HalfExtents, 0.5f);
            DrawVec3Control("Offset", box.Offset);
            DrawColliderMaterial(box.Material);
        }

        template <>
        void DrawComponent<SphereColliderComponent>(Actor& entity, EditorContext& context)
        {
            auto& sphere = entity.GetComponent<SphereColliderComponent>();
            ImGui::DragFloat("Radius", &sphere.Radius, 0.01f, 0.001f, 1000.0f);
            DrawVec3Control("Offset", sphere.Offset);
            DrawColliderMaterial(sphere.Material);
        }

        template <>
        void DrawComponent<ScriptComponent>(Actor& entity, EditorContext& context)
        {
            Inspector::ScriptComponentPanel(entity, entity.GetComponent<ScriptComponent>(),
                                            context);
        }
        template <>
        void DrawComponent<SkyComponent>(Actor& entity, EditorContext& context)
        {
            auto& sky = entity.GetComponent<SkyComponent>();
            char  buffer[512];
            Memory::Fill(buffer, 0, sizeof(buffer));
            PathView path = sky.EnvironmentPath;
            Memory::Copy(buffer, path.Raw(), path.Size() < 511 ? path.Size() : 511);
            // On Enter, not per keystroke: each change loads an HDR.
            if (ImGui::InputText("Environment", buffer, sizeof(buffer),
                                 ImGuiInputTextFlags_EnterReturnsTrue))
                sky.EnvironmentPath = Path(buffer);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("An equirectangular .hdr, e.g. assets/env/birchwood_4k.hdr.\n"
                                  "Drawn behind the scene and lighting it.\nPress Enter to load.");
        }

        template <>
        void DrawComponent<AudioListenerComponent>(Actor& entity, EditorContext& context)
        {
            // Inspector::AudioListenerComponentPanel(entity, entity.GetComponent<AudioListenerComponent>(),
            //                                 context);
        }

        template <typename T>
        void DrawComponentNode(Actor& entity, StringView name, EditorContext& context)
        {
            if (!entity.HasComponent<T>()) return;

            ImGuiTreeNodeFlags nodeFlags = ImGuiTreeNodeFlags_DefaultOpen
                                         | ImGuiTreeNodeFlags_AllowOverlap;

            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));
            bool opened = ImGui::TreeNodeEx(
                reinterpret_cast<void*>(typeid(T).hash_code()), nodeFlags, "%s",
                name.Raw());

            ImGui::SameLine(ImGui::GetWindowWidth() - 25.0f);
            bool removeComponent = ImGui::Button("-", ImVec2(20, 20));
            ImGui::PopStyleVar();

            if (opened)
            {
                DrawComponent<T>(entity, context);
                ImGui::TreePop();
            }

            if (removeComponent) entity.RemoveComponent<T>();
        }
    }; // namespace

    namespace
    {
        constexpr const char* kActorPayload = "VT_HIERARCHY_ACTOR";

        Actor CreateActor(Scene& scene, const char* name, entt::entity parent)
        {
            Actor actor = scene.AddActor();
            actor.AddComponent<TagComponent>(name);
            actor.AddComponent<TransformComponent>();
            // A new child starts at its parent's origin.
            if (parent != entt::null) scene.SetParent(actor, parent, false);
            return actor;
        }

        /// A row of the tree as drawn this frame.
        struct HierarchyRow
        {
            entt::entity Entity;
            u32          Depth;
        };
    } // namespace

    bool SceneHierarchyWindow::IsExpanded(entt::entity actor) const
    {
        auto it = m_Expanded.Find(entt::to_integral(actor));
        return it != m_Expanded.end() && it->Value;
    }
    void SceneHierarchyWindow::SetExpanded(entt::entity actor, bool expanded)
    {
        m_Expanded[entt::to_integral(actor)] = expanded;
    }

    void SceneHierarchyWindow::OnDraw(EditorContext& context)
    {
        Scene&       scene    = context.ActiveScene();
        auto&        registry = scene.Registry();
        entt::entity selected = context.Selection();

        // Changes wait until the tree is drawn: they reshape it.
        struct Reparent
        {
            entt::entity Child, Parent;
        };
        Vector<entt::entity> removed;
        Vector<Reparent>     reparents;
        Vector<entt::entity> newChildOf;

        // The visible rows, depth-first: an actor's children only when it's
        // expanded. Only the rows on screen are drawn (ImGuiListClipper): a
        // played scene can have hundreds of actors (bullet holes, debris).
        Vector<HierarchyRow> rows;
        {
            Vector<HierarchyRow> stack;
            auto                 roots = scene.RootActors();
            for (usize i = roots.Size(); i-- > 0;) stack.PushBack({roots[i], 0});
            while (!stack.Empty())
            {
                HierarchyRow row = stack.Back();
                stack.PopBack();
                rows.PushBack(row);
                if (!IsExpanded(row.Entity)) continue;
                const auto& children = scene.Children(row.Entity);
                for (usize i = children.Size(); i-- > 0;)
                    stack.PushBack({children[i], row.Depth + 1});
            }
        }

        const f32 indent = ImGui::GetStyle().IndentSpacing;
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(rows.Size()));
        while (clipper.Step())
        {
            for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
            {
                const auto& row         = rows[static_cast<usize>(index)];
                entt::entity entityID   = row.Entity;
                Actor       entity(entityID, scene);
                const char* tag = "Untagged";
                if (entity.HasComponent<TagComponent>())
                    tag = entity.GetComponent<TagComponent>();
                bool hasChildren = !scene.Children(entityID).Empty();

                ImGui::PushID(static_cast<int>(entt::to_integral(entityID)));
                if (row.Depth) ImGui::Indent(indent * static_cast<f32>(row.Depth));

                // NoTreePushOnOpen: the tree is flattened into rows, each
                // indented by its depth, so the clipper can skip any of them.
                ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow
                                         | ImGuiTreeNodeFlags_OpenOnDoubleClick
                                         | ImGuiTreeNodeFlags_SpanAvailWidth
                                         | ImGuiTreeNodeFlags_AllowOverlap
                                         | ImGuiTreeNodeFlags_NoTreePushOnOpen;
                if (!hasChildren) flags |= ImGuiTreeNodeFlags_Leaf;
                if (selected == entityID) flags |= ImGuiTreeNodeFlags_Selected;

                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));
                ImGui::SetNextItemOpen(hasChildren && IsExpanded(entityID));
                ImGui::TreeNodeEx("##actor", flags, "%s", tag);
                if (ImGui::IsItemToggledOpen())
                    SetExpanded(entityID, !IsExpanded(entityID));
                else if (ImGui::IsItemClicked()) context.Select(entityID);

                // Drag an actor onto another to make it a child.
                if (ImGui::BeginDragDropSource())
                {
                    u32 payload = entt::to_integral(entityID);
                    ImGui::SetDragDropPayload(kActorPayload, &payload, sizeof(payload));
                    ImGui::TextUnformatted(tag);
                    ImGui::EndDragDropSource();
                }
                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kActorPayload))
                    {
                        auto child = static_cast<entt::entity>(*static_cast<const u32*>(payload->Data));
                        reparents.PushBack({child, entityID});
                    }
                    ImGui::EndDragDropTarget();
                }

                if (ImGui::BeginPopupContextItem("##actorMenu"))
                {
                    context.Select(entityID);
                    if (ImGui::MenuItem("Edit Blueprint"))
                        if (auto blueprint = context.Windows.Get<BlueprintEditorWindow>())
                            blueprint->OpenFor(entityID);
                    ImGui::Separator();
                    if (ImGui::MenuItem("Create Child Actor")) newChildOf.PushBack(entityID);
                    if (ImGui::MenuItem("Unparent", nullptr, false,
                                        scene.Parent(entityID) != entt::null))
                        reparents.PushBack({entityID, entt::null});
                    ImGui::Separator();
                    if (ImGui::MenuItem("Delete")) removed.PushBack(entityID);
                    ImGui::EndPopup();
                }

                ImGui::SameLine(ImGui::GetWindowWidth() - 25.0f);
                bool remove = ImGui::Button("-", ImVec2(20, 20));
                ImGui::PopStyleVar();
                if (remove) removed.PushBack(entityID);

                if (row.Depth) ImGui::Unindent(indent * static_cast<f32>(row.Depth));
                ImGui::PopID();
            }
        }

        // Dropping on empty space makes the actor a root. The rows' own
        // targets win over this one where they overlap (ImGui prefers the
        // smallest target).
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (ImGui::BeginDragDropTargetCustom(window->InnerRect,
                                             ImGui::GetID("##hierarchyRoot")))
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kActorPayload))
                reparents.PushBack(
                    {static_cast<entt::entity>(*static_cast<const u32*>(payload->Data)),
                     entt::null});
            ImGui::EndDragDropTarget();
        }

        for (const auto& reparent : reparents)
        {
            if (!registry.valid(reparent.Child)) continue;
            if (!scene.SetParent(reparent.Child, reparent.Parent))
                VtWarnTag("Editor", "Can't parent an actor to itself or to one of its children");
            else if (reparent.Parent != entt::null)
                SetExpanded(reparent.Parent, true);
        }
        for (auto parent : newChildOf)
        {
            if (!registry.valid(parent)) continue;
            Actor child = CreateActor(scene, "Actor", parent);
            SetExpanded(parent, true);
            context.Select(child);
        }
        for (const auto entityID : removed)
        {
            if (!registry.valid(entityID)) continue; // a child of one removed before
            Actor selection = context.Selection();
            if (selection
                && (entityID == context.Selection()
                    || scene.IsDescendantOf(context.Selection(), entityID)))
                context.ClearSelection();
            scene.RemoveActor(Actor(entityID, scene));
        }

        // Clicking empty space deselects.
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)
            && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered())
            context.ClearSelection();

        if (ImGui::BeginPopupContextWindow(nullptr,
                                           ImGuiPopupFlags_MouseButtonRight
                                               | ImGuiPopupFlags_NoOpenOverItems))
        {
            if (ImGui::MenuItem("Create Empty Actor"))
                context.Select(CreateActor(scene, "Actor", entt::null));
            if (ImGui::MenuItem("Create Sky"))
            {
                Actor sky = CreateActor(scene, "Sky", entt::null);
                sky.AddComponent<SkyComponent>();
                context.Select(sky);
            }
            ImGui::EndPopup();
        }
    }

    void InspectorWindow::OnDraw(EditorContext& context)
    {
        Actor entity = context.Selection();
        if (!entity)
        {
            ImGui::TextDisabled("Select an actor to inspect it");
            return;
        }

        DrawComponentNode<TagComponent>(entity, "Tag", context);
        DrawComponentNode<TransformComponent>(entity, "Transform", context);
        DrawComponentNode<CameraComponent>(entity, "Camera", context);
        DrawComponentNode<SpriteComponent>(entity, "Sprite", context);
        DrawComponentNode<MeshComponent>(entity, "Mesh", context);
        DrawComponentNode<AnimationComponent>(entity, "Animation", context);
        DrawComponentNode<ScriptComponent>(entity, "Script", context);
        DrawComponentNode<RigidBodyComponent>(entity, "Rigid Body", context);
        DrawComponentNode<BoxColliderComponent>(entity, "Box Collider", context);
        DrawComponentNode<SphereColliderComponent>(entity, "Sphere Collider", context);
        DrawComponentNode<SkyComponent>(entity, "Sky", context);
        DrawComponentNode<AudioListenerComponent>(entity, "Audio Listener", context);

        ImGui::Separator();
        if (ImGui::Button("Add Component", ImVec2(-1.0f, 0.0f)))
            ImGui::OpenPopup("AddComponent");
        if (ImGui::BeginPopup("AddComponent"))
        {
            auto item = [&]<typename T>(const char* name)
            {
                if (entity.HasComponent<T>() || !ImGui::MenuItem(name)) return;
                entity.AddComponent<T>();
                ImGui::CloseCurrentPopup();
            };
            item.operator()<TagComponent>("Tag");
            item.operator()<TransformComponent>("Transform");
            item.operator()<SpriteComponent>("Sprite");
            item.operator()<MeshComponent>("Mesh");
            item.operator()<CameraComponent>("Camera");
            item.operator()<AnimationComponent>("Animation");
            item.operator()<ScriptComponent>("Script");
            item.operator()<RigidBodyComponent>("Rigid Body");
            item.operator()<BoxColliderComponent>("Box Collider");
            item.operator()<SphereColliderComponent>("Sphere Collider");
            item.operator()<SkyComponent>("Sky");
            // item.operator()<AudioListenerComponent>("Audio Listener");
            ImGui::EndPopup();
        }
    }
}; // namespace Vortex::Editor
