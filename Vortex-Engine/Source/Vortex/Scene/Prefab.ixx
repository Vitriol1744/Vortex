/*
 * Created by v1tr10l7 on 09.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Asset/Asset.hpp>
#include <Vortex/Scene/Scene.hpp>

export module Vortex.Scene.Prefab;

export extern "C++"
{
    namespace Vortex 
    {
        class Prefab final : public Asset
        {
            public:
                Prefab();

                inline static enum AssetType StaticType() { return AssetType::ePrefab; }
                inline enum AssetType AssetType() const override { return StaticType(); }

            private:
                ::Ref<Scene> m_Scene;
                UUID m_RootID = 0;
        };
    }; 
};
