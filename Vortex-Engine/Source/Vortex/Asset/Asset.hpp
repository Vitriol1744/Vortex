/*
 * Created by v1tr10l7 on 07.06.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

import Prism.Core.UUID;
import Prism.Memory.RefCounted;
import Prism.Utility.Path;
#include <Vortex/Asset/Export.hpp>

namespace Vortex
{
    using AssetHandle = UUID;

    enum class AssetType
    {
        eNone = 0,
        eTexture2D,
        eTexture3D,
        eMaterial,
        eMesh,
        eShader,
        eAudioClip,
        eFont,
        eScript,
        ePrefab,
        eAnimation,
        ePhysicsMaterial,
        eParticleSystem,
        eRenderPipeline,
        ePostProcessingEffect
    };

    struct AssetMetadata
    {
        AssetHandle         Handle;
        AssetType           Type;
        Path                FilePath;
        Path                SourcePath;
        Vector<AssetHandle> Dependencies;
        bool                IsLoaded;
    };

    class VT_ASSET_API Asset : public RefCounted<Asset>
    {
      public:
        virtual ~Asset() {}

        virtual AssetType AssetType() const = 0;

      private:
        AssetHandle m_Handle;
    };
}; // namespace Vortex
