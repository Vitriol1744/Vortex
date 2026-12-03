/*
 * Created by v1tr10l7 on 15.09.2024.
 * Copyright (c) 2024-2024, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <Nexus/EditorContext.hpp>

import Prism.Containers.UnorderedMap;

namespace Vortex::Editor
{
    /// The actors of the active scene as a tree; selects, adds and removes
    /// them, and parents them by drag and drop (onto an actor: becomes its
    /// child; onto empty space: becomes a root).
    class SceneHierarchyWindow final : public EditorWindow
    {
      public:
        SceneHierarchyWindow()
            : EditorWindow("Scene Hierarchy")
        {
        }
        void OnDraw(EditorContext& context) override;

      private:
        /// Actors whose children are shown (entt::to_integral of each). Ids
        /// are the same in the edit scene and its runtime copy.
        UnorderedMap<u32, bool> m_Expanded;

        bool                    IsExpanded(entt::entity actor) const;
        void                    SetExpanded(entt::entity actor, bool expanded);
    };

    /// Components of the selected actor.
    class InspectorWindow final : public EditorWindow
    {
      public:
        InspectorWindow()
            : EditorWindow("Inspector")
        {
        }
        void OnDraw(EditorContext& context) override;
    };
}; // namespace Vortex::Editor
