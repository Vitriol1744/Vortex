/*
 * Created by v1tr10l7 on 30.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Nexus.GameViewportWindow;

import Prism.Memory.Ref;
import Nexus.EditorWindow;
import Vortex.RHI;
import Vortex.Renderer.RenderTarget;

export extern "C++"
{
    namespace Vortex::Editor
    {
        /**
         * The scene as the game sees it: through the primary CameraComponent
         * (Scene::PrimaryCamera), in every mode, so a camera can be framed
         * before pressing Play. Shows "No camera" when the scene has none.
         * In Play it's the game screen: clicking it captures the mouse.
         */
        class GameViewportWindow final : public EditorWindow
        {
          public:
            GameViewportWindow();

            void OnUpdate(EditorContext& context, float deltaTime) override;
            void OnRender(EditorContext& context) override;
            void OnDraw(EditorContext& context) override;
            void OnBeforeBegin(EditorContext& context) override;
            void OnAfterBegin(EditorContext& context) override;

          private:
            ::Ref<SceneRenderTarget> m_Target = nullptr;
            RHI::Extent2D            m_Size   = {1, 1};
            /// Drawn last frame (not a hidden tab): only then is it rendered.
            bool                     m_Visible   = true;
            /// The last render had a camera, so m_Target holds its picture.
            bool                     m_HasCamera = false;
            /// Play just started: bring this tab to the front.
            bool                     m_FocusNext = false;
            bool                     m_WasPlaying = false;
            f32                      m_ImageMinX = 0.0f, m_ImageMinY = 0.0f;
            f32                      m_ImageWidth = 0.0f, m_ImageHeight = 0.0f;

            /// Hands the game view's rect to scripts (Vortex.Viewport.Main).
            void                     PublishViewport();
            void                     DrawNoCamera();
            /// Crosshair and controls of the built-in first-person character.
            void                     DrawFirstPersonHud();
        };
    } // namespace Vortex::Editor
}
