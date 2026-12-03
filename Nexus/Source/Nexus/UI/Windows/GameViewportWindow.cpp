/*
 * Created by v1tr10l7 on 30.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Nexus/EditorContext.hpp>

#include <imgui.h>
#include <imgui_internal.h>

#include <Vortex/Core/Profiler.hpp>
#include <Vortex/Renderer/ImGui/ImGui.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Scene/FirstPerson.hpp>
#include <Vortex/Scene/SceneRenderer.hpp>
#include <Vortex/Script/ScriptEngine.hpp>

import Nexus.GameViewportWindow;
import Vortex.Renderer;

namespace Vortex::Editor
{
    GameViewportWindow::GameViewportWindow()
        : EditorWindow("Game")
    {
        // Always there, like the editor viewport: it decides where a click
        // may capture the mouse.
        Closable = false;
        Flags    = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    }

    void GameViewportWindow::OnUpdate(EditorContext& context, float)
    {
        bool playing = context.Scenes.State() == SceneState::ePlay;
        if (playing && !m_WasPlaying) m_FocusNext = true;
        m_WasPlaying = playing;
    }

    void GameViewportWindow::OnRender(EditorContext& context)
    {
        // A hidden tab doesn't render the scene a second time.
        bool visible = m_Visible;
        m_Visible    = false;
        if (!visible)
        {
            FirstPerson::SetCaptureAllowed(false);
            // Scripts keep the last size, but nothing hovers a hidden tab.
            ScriptViewportInfo viewport = ScriptEngine::MainViewport();
            viewport.Hovered = viewport.Focused = false;
            ScriptEngine::SetMainViewport(viewport);
            return;
        }

        if (!m_Target)
            m_Target = CreateRef<SceneRenderTarget>(RHI::Extent2D{1280, 720}, "Game view");
        auto size = m_Target->Size();
        if (size.Width != m_Size.Width || size.Height != m_Size.Height)
            m_Target->Resize(m_Size);

        f32 aspect = static_cast<f32>(m_Size.Width)
                   / static_cast<f32>(m_Size.Height ? m_Size.Height : 1);
        Camera* camera = context.ActiveScene().PrimaryCamera(aspect);
        // No camera: nothing is rendered, and OnDraw shows a message instead
        // of the target (which would still hold the last picture).
        m_HasCamera    = camera != nullptr;
        if (!camera) return;
        SceneRenderer::AddToGraph(Renderer::Graph(), context.ActiveScene(), *camera,
                                  *m_Target, {});
    }

    void GameViewportWindow::OnBeforeBegin(EditorContext&)
    {
        // First run: a tab next to the editor viewport.
        if (ImGuiWindow* viewport = ImGui::FindWindowByName("Viewport");
            viewport && viewport->DockId)
            ImGui::SetNextWindowDockID(viewport->DockId, ImGuiCond_FirstUseEver);
        if (m_FocusNext) ImGui::SetNextWindowFocus();
        m_FocusNext = false;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    }
    void GameViewportWindow::OnAfterBegin(EditorContext&) { ImGui::PopStyleVar(); }

    void GameViewportWindow::OnDraw(EditorContext& context)
    {
        VtProfileFunction();
        m_Visible     = true;

        ImVec2 region = ImGui::GetContentRegionAvail();
        m_Size.Width  = static_cast<u32>(region.x > 1.0f ? region.x : 1.0f);
        m_Size.Height = static_cast<u32>(region.y > 1.0f ? region.y : 1.0f);

        ImVec2 min    = ImGui::GetCursorScreenPos();
        m_ImageMinX   = min.x;
        m_ImageMinY   = min.y;
        m_ImageWidth  = static_cast<f32>(m_Size.Width);
        m_ImageHeight = static_cast<f32>(m_Size.Height);
        PublishViewport();

        if (!m_Target || !m_HasCamera)
        {
            FirstPerson::SetCaptureAllowed(false);
            DrawNoCamera();
            return;
        }

        UI::Image(m_Target->Color(), ImVec2(m_ImageWidth, m_ImageHeight));
        FirstPerson::SetCaptureAllowed(ImGui::IsItemHovered());

        auto& registry = context.ActiveScene().Registry();
        auto  players  = registry.view<FirstPersonControllerComponent>();
        if (context.Scenes.State() == SceneState::ePlay && players.begin() != players.end())
            DrawFirstPersonHud();
    }

    void GameViewportWindow::PublishViewport()
    {
        // ImGui positions are in screen space with multi-viewports on; scripts
        // get them relative to the main window, like the mouse position.
        ImVec2                     origin = ImGui::GetMainViewport()->Pos;
        ScriptViewportInfo viewport{};
        viewport.X       = m_ImageMinX - origin.x;
        viewport.Y       = m_ImageMinY - origin.y;
        viewport.Width   = m_Size.Width;
        viewport.Height  = m_Size.Height;
        viewport.Hovered = ImGui::IsWindowHovered();
        viewport.Focused = ImGui::IsWindowFocused();
        ScriptEngine::SetMainViewport(viewport);
    }

    void GameViewportWindow::DrawNoCamera()
    {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2      min{m_ImageMinX, m_ImageMinY};
        ImVec2      max{m_ImageMinX + m_ImageWidth, m_ImageMinY + m_ImageHeight};
        draw->AddRectFilled(min, max, IM_COL32(0, 0, 0, 255));

        const char* title = "No camera in scene";
        const char* hint  = "Add a Camera component with Primary checked to an actor";
        ImVec2      titleSize = ImGui::CalcTextSize(title);
        ImVec2      hintSize  = ImGui::CalcTextSize(hint);
        f32         centerX   = m_ImageMinX + m_ImageWidth * 0.5f;
        f32         centerY   = m_ImageMinY + m_ImageHeight * 0.5f;
        draw->AddText({centerX - titleSize.x * 0.5f, centerY - titleSize.y - 2.0f},
                      IM_COL32(230, 230, 235, 255), title);
        draw->AddText({centerX - hintSize.x * 0.5f, centerY + 2.0f},
                      IM_COL32(140, 140, 150, 255), hint);
        // Keeps the window's content size (and its layout) as with the image.
        ImGui::Dummy(ImVec2(m_ImageWidth, m_ImageHeight));
    }

    void GameViewportWindow::DrawFirstPersonHud()
    {
        ImDrawList* draw     = ImGui::GetWindowDrawList();
        ImVec2      center   = {m_ImageMinX + m_ImageWidth * 0.5f,
                                m_ImageMinY + m_ImageHeight * 0.5f};
        bool        captured = FirstPerson::IsMouseCaptured();

        // Crosshair: four ticks around a gap, with a dark outline.
        constexpr f32 kGap = 5.0f, kLength = 9.0f;
        const ImVec2  directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int pass = 0; pass < 2; ++pass)
            for (const auto& d : directions)
            {
                ImVec2 from{center.x + d.x * kGap, center.y + d.y * kGap};
                ImVec2 to{center.x + d.x * (kGap + kLength), center.y + d.y * (kGap + kLength)};
                draw->AddLine(from, to, pass == 0 ? IM_COL32(0, 0, 0, 160) : IM_COL32(255, 255, 255, 230),
                              pass == 0 ? 4.0f : 2.0f);
            }
        draw->AddCircleFilled(center, 1.5f, IM_COL32(255, 255, 255, 230));

        const char* hint
            = captured ? "WASD move   Space jump   Shift sprint   LMB shoot   Esc release mouse"
                       : "Click the viewport to play";
        ImVec2 size = ImGui::CalcTextSize(hint);
        ImVec2 at{center.x - size.x * 0.5f, m_ImageMinY + m_ImageHeight - size.y - 18.0f};
        draw->AddRectFilled({at.x - 10, at.y - 6}, {at.x + size.x + 10, at.y + size.y + 6},
                            IM_COL32(0, 0, 0, 140), 6.0f);
        draw->AddText(at, captured ? IM_COL32(220, 220, 225, 255) : IM_COL32(255, 210, 90, 255),
                      hint);
    }
} // namespace Vortex::Editor
