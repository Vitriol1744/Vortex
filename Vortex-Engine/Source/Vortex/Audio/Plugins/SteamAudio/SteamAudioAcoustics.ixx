/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.SteamAudio.Acoustics;

import Prism.Containers.Vector;
import Prism.Memory.Scope;
import Prism.String.StringView;
import Prism.Utility.PathView;
import Vortex.Audio.Acoustics;
import Vortex.Audio.Device;

// Steam Audio's opaque handles (IPLContext is a _IPLContext_t*, and so on),
// so phonon.h stays in the implementation files.
extern "C++"
{
    struct _IPLContext_t;
    struct _IPLScene_t;
    struct _IPLStaticMesh_t;
    struct _IPLInstancedMesh_t;
    struct _IPLSimulator_t;
    struct _IPLSource_t;
    struct _IPLProbeBatch_t;
}

/**
 * IAudioAcoustics on Steam Audio (phonon.h): the scene, the simulator and
 * its sources, probe baking. Built only with VT_ENABLE_STEAM_AUDIO.
 *
 * It owns the IPLContext; SteamAudioSpatializer shares it so both work on
 * the same scene and settings.
 */
export extern "C++"
{
    namespace Vortex
    {
        class SteamAudioAcoustics final : public IAudioAcoustics
        {
          public:
            SteamAudioAcoustics();
            ~SteamAudioAcoustics() override;

            SteamAudioAcoustics(const SteamAudioAcoustics&)            = delete;
            SteamAudioAcoustics& operator=(const SteamAudioAcoustics&) = delete;

            StringView Name() const override;

            // Lifetime
            bool Initialize(const AcousticsSettings& settings) override;
            void Shutdown() override;

            // Scene geometry
            AcousticMeshHandle AddStaticMesh(const AcousticMeshDesc& mesh) override;
            AcousticMeshHandle AddDynamicMesh(const AcousticMeshDesc& mesh,
                                              const f32 transform[16]) override;
            void SetMeshTransform(AcousticMeshHandle mesh,
                                  const f32          transform[16]) override;
            void RemoveMesh(AcousticMeshHandle mesh) override;
            void CommitScene() override;
            bool ExportSceneObj(PathView path) const override;

            // Sources and listener
            AcousticSourceHandle CreateSource(const AcousticSourceSettings& settings) override;
            void DestroySource(AcousticSourceHandle source) override;
            void SetSourceTransform(AcousticSourceHandle source,
                                    const f32 position[3],
                                    const f32 forward[3]) override;
            void SetListener(const AudioListener& listener) override;

            // Simulation
            void RunDirectSimulation() override;
            void RunReflectionsSimulation() override;
            void RunPathingSimulation() override;
            bool SourceResult(AcousticSourceHandle  source,
                              AcousticSourceResult& out) const override;

            // Baking
            AcousticProbeBatchHandle GenerateProbes(const AcousticProbeSettings& settings) override;
            void RemoveProbeBatch(AcousticProbeBatchHandle batch) override;
            bool BakeReflections(AcousticProbeBatchHandle batch,
                                 void (*progress)(f32 fraction, void* user),
                                 void* user) override;
            bool BakePathing(AcousticProbeBatchHandle batch,
                             void (*progress)(f32 fraction, void* user),
                             void* user) override;
            bool SaveProbeBatch(AcousticProbeBatchHandle batch,
                                PathView                 path) const override;
            AcousticProbeBatchHandle LoadProbeBatch(PathView path) override;

            /// Shared with SteamAudioSpatializer.
            _IPLContext_t*           Context() const;
            const AcousticsSettings& Settings() const;

          private:
            AcousticsSettings          m_Settings;
            _IPLContext_t*             m_Context   = nullptr;
            _IPLScene_t*               m_Scene     = nullptr;
            _IPLSimulator_t*           m_Simulator = nullptr;
            /// Dynamic meshes are instanced meshes, each over its own
            /// sub-scene holding a static mesh.
            Vector<_IPLStaticMesh_t*>    m_StaticMeshes;
            Vector<_IPLInstancedMesh_t*> m_InstancedMeshes;
            Vector<_IPLSource_t*>        m_Sources;
            Vector<_IPLProbeBatch_t*>    m_ProbeBatches;
        };

        Scope<SteamAudioAcoustics> CreateSteamAudioAcoustics();
    } // namespace Vortex
}
