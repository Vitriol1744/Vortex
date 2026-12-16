/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;
#include <Nexus/EditorContext.hpp>
#include <Vortex/Scene/Components.hpp>
#include <imgui_node_editor.h>

module Nexus.UI.Windows.BlueprintEditorWindow;

namespace ed = ax::NodeEditor;

namespace Vortex::Editor
{
    namespace 
    {
        enum : i32
        {
            kOnPlayNode = 1,
            kOnPlayExecOut,
            kPrintNode,
            kPrintExecIn,
            kPrintExecOut,
            kPrintText,
            kExecLink,
        };
    }; // namespace

    BlueprintEditorWindow::BlueprintEditorWindow()
        : EditorWindow("Blueprint Editor", "Tools")
    {
        Open = false;
        Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    }
    BlueprintEditorWindow::~BlueprintEditorWindow()
    {
        if (m_Editor) ed::DestroyEditor(m_Editor);
    }

    void BlueprintEditorWindow::OnAttach(EditorContext&)
    {
        ed::Config config;
        config.SettingsFile = nullptr;
        m_Editor = ed::CreateEditor(&config);
    }

    void BlueprintEditorWindow::OpenFor(entt::entity actor)
    {
        m_Actor = actor;
        Open = true;
        m_FocusNext = true;
    }
    void BlueprintEditorWindow::OnBeforeBegin(EditorContext&)
    {
        if (!m_FocusNext) return;
        ImGui::SetNextWindowFocus();
        m_FocusNext = false;
    }

    void BlueprintEditorWindow::OnDraw(EditorContext& context)
    {
        Scene& scene = context.ActiveScene();
        if (m_Actor == entt::null || !scene.Registry().valid(m_Actor))
        {
            ImGui::TextDisabled("Right-click an actor in the Hierarchy > Edit Blueprint");
            return;
        }

        Actor actor(m_Actor, scene);
        const char* tag = "Untagged";
        if (actor.HasComponent<TagComponent>())
            tag = actor.GetComponent<TagComponent>();
        ImGui::Text("Blueprint: %s", tag);
        ImGui::Separator();

        DrawGraph();
    }

    void BlueprintEditorWindow::DrawGraph()
    {
        ed::SetCurrentEditor(m_Editor);
        ed::Begin("##BlueprintCanvas");

        if (m_FirstFrame)
        {
            ed::SetNodePosition(kOnPlayNode, ImVec2(0.0f, 0.0f));
            ed::SetNodePosition(kPrintNode, ImVec2(260.0f, 0.0f));
        }

        // Event OnPlay [exec >]
        ed::BeginNode(kOnPlayNode);
        ImGui::TextUnformatted("Event OnPlay");
        ed::BeginPin(kOnPlayExecOut, ed::PinKind::Output);
        ImGui::TextUnformatted("Exec >");
        ed::EndPin();
        ed::EndNode();

        // [> exec] Print [exec >]
        // [Text] "Hello, World"
        ed::BeginNode(kPrintNode);
        ImGui::TextUnformatted("Print");
        ed::BeginPin(kPrintExecIn, ed::PinKind::Input);
        ImGui::TextUnformatted("> Exec");
        ed::EndPin();
        ImGui::SameLine();
        ed::BeginPin(kPrintExecOut, ed::PinKind::Output);
        ImGui::TextUnformatted("Exec >");
        ed::EndPin();
        ed::BeginPin(kPrintText, ed::PinKind::Input);
        ImGui::TextUnformatted("Text \"Hello, World\"");
        ed::EndPin();
        ed::EndNode();

        ed::Link(kExecLink, kOnPlayExecOut, kPrintExecIn);

        ed::End();
        if (m_FirstFrame) ed::NavigateToContent(0.0f);
        ed::SetCurrentEditor(nullptr);
        m_FirstFrame = false;


    }
};
