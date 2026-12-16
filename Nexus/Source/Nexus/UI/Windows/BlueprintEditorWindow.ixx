/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Scene/Actor.hpp>

export module Nexus.UI.Windows.BlueprintEditorWindow;

import Nexus.EditorWindow;

export
{
    namespace ax::NodeEditor
    {
        struct EditorContext;
    }

    namespace Vortex::Editor 
    {
        class BlueprintEditorWindow final : public EditorWindow 
        {
            public:
                BlueprintEditorWindow();
                ~BlueprintEditorWindow() override;

                void OpenFor(entt::entity actor);

                void OnAttach(EditorContext& context) override;
                void OnBeforeBegin(EditorContext& context) override;
                void OnDraw(EditorContext& context) override;

            private:
                ax::NodeEditor::EditorContext* m_Editor = nullptr;
                entt::entity m_Actor = entt::null;
                bool m_FocusNext = false;
                bool m_FirstFrame = true;

                void DrawGraph();
        };
    }
}
