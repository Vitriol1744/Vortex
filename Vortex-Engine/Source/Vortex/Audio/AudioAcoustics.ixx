/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.Acoustics;

import Prism.Containers.Span;
import Prism.String.StringView;
import Prism.Utility.PathView;
import Vortex.Audio.Device;

/**
 * Geometry-aware sound propagation, at the level of Steam Audio: the scene's
 * meshes and materials decide how sound is occluded, transmitted through
 * walls, reflected (reverb) and routed around corners (pathing).
 *
 *   acoustics->Initialize(settings);
 *   AcousticMeshHandle level = acoustics->AddStaticMesh(levelMesh);
 *   acoustics->CommitScene();
 *   AcousticSourceHandle gun = acoustics->CreateSource({});
 *   // every frame:
 *   acoustics->SetListener(listener);
 *   acoustics->SetSourceTransform(gun, position, forward);
 *   acoustics->RunDirectSimulation();      // occlusion, transmission
 *   acoustics->RunReflectionsSimulation(); // usually on a worker thread
 *
 * The audio thread reads the latest results through SourceResult, typically
 * from the spatializer that renders the voice.
 */
export extern "C++"
{
    namespace Vortex
    {
        struct AcousticMeshHandle
        {
            u64            Value = 0;
            constexpr bool IsValid() const { return Value != 0; }
        };
        struct AcousticSourceHandle
        {
            u64            Value = 0;
            constexpr bool IsValid() const { return Value != 0; }
        };
        struct AcousticProbeBatchHandle
        {
            u64            Value = 0;
            constexpr bool IsValid() const { return Value != 0; }
        };

        /// Per-band values are low (~400 Hz), mid (~2.5 kHz), high (~15 kHz).
        struct AcousticMaterial
        {
            f32 Absorption[3]   = {0.10f, 0.20f, 0.30f};
            f32 Scattering      = 0.05f;
            f32 Transmission[3] = {0.10f, 0.05f, 0.03f};
        };

        struct AcousticMeshDesc
        {
            /// xyz per vertex, in world space for static meshes.
            Span<const f32>              Vertices;
            /// Three indices per triangle.
            Span<const u32>              Indices;
            /// One index into Materials per triangle.
            Span<const u32>              TriangleMaterials;
            Span<const AcousticMaterial> Materials;
        };

        enum class AcousticSimulationFlags : u32
        {
            eNone         = 0,
            eOcclusion    = 1u << 0,
            eTransmission = 1u << 1,
            eReflections  = 1u << 2,
            ePathing      = 1u << 3,
            eAll          = 0xfu,
        };
        constexpr AcousticSimulationFlags operator|(AcousticSimulationFlags a,
                                                    AcousticSimulationFlags b)
        {
            return static_cast<AcousticSimulationFlags>(static_cast<u32>(a)
                                                        | static_cast<u32>(b));
        }
        constexpr bool HasFlag(AcousticSimulationFlags flags,
                               AcousticSimulationFlags flag)
        {
            return (static_cast<u32>(flags) & static_cast<u32>(flag)) != 0;
        }

        enum class AcousticOcclusionModel : u8
        {
            /// One ray from listener to source.
            eRaycast,
            /// Several rays over a sphere around the source: partial
            /// occlusion.
            eVolumetric,
        };

        struct AcousticsSettings
        {
            u32                     SampleRate         = 48000;
            /// Frames per audio block; must match the mixer's.
            u32                     FrameSize          = 512;
            u32                     MaxSources         = 64;
            AcousticSimulationFlags Simulation
                = AcousticSimulationFlags::eOcclusion
                | AcousticSimulationFlags::eTransmission;
            /// Reflections: rays, bounces, and the length of the impulse
            /// response in seconds.
            u32                     ReflectionRays     = 4096;
            u32                     ReflectionBounces  = 16;
            f32                     ReflectionDuration = 2.0f;
            /// Ambisonics order of the reverb (1 is 4 channels).
            u32                     AmbisonicsOrder    = 1;
            /// 0 picks the number of hardware threads.
            u32                     Threads            = 0;
            /// Use the GPU (OpenCL/Radeon Rays) for reflections if available.
            bool                    UseGpu             = false;
        };

        struct AcousticSourceSettings
        {
            AcousticSimulationFlags Simulation   = AcousticSimulationFlags::eOcclusion
                                               | AcousticSimulationFlags::eTransmission;
            AcousticOcclusionModel  Occlusion    = AcousticOcclusionModel::eRaycast;
            /// Radius of the sphere for volumetric occlusion, in meters.
            f32                     SourceRadius = 1.0f;
            u32                     OcclusionSamples = 16;
        };

        /// What the last simulation found for one source.
        struct AcousticSourceResult
        {
            /// 1 is unoccluded.
            f32 Occlusion       = 1.0f;
            f32 Transmission[3] = {1.0f, 1.0f, 1.0f};
            /// Frequency-dependent loss in air, per band.
            f32 AirAbsorption[3] = {1.0f, 1.0f, 1.0f};
            /// Directivity of the source toward the listener.
            f32 Directivity     = 1.0f;
        };

        struct AcousticProbeSettings
        {
            /// The box to fill with probes, in world space.
            f32 Center[3]   = {0.0f, 0.0f, 0.0f};
            f32 Extents[3]  = {50.0f, 10.0f, 50.0f};
            /// Meters between probes on the floor grid.
            f32 Spacing     = 2.0f;
            /// Height of the probes above the floor.
            f32 Height      = 1.5f;
        };

        class IAudioAcoustics
        {
          public:
            virtual ~IAudioAcoustics() = default;

            virtual StringView Name() const = 0;

            // Lifetime -----------------------------------------------------

            virtual bool Initialize(const AcousticsSettings& settings) = 0;
            virtual void Shutdown() = 0;

            // Scene geometry -----------------------------------------------

            virtual AcousticMeshHandle AddStaticMesh(const AcousticMeshDesc& mesh) = 0;
            /// A mesh that moves (doors, vehicles); `transform` is a
            /// column-major 4x4 matrix.
            virtual AcousticMeshHandle AddDynamicMesh(const AcousticMeshDesc& mesh,
                                                      const f32 transform[16])
                = 0;
            virtual void SetMeshTransform(AcousticMeshHandle mesh,
                                          const f32          transform[16])
                = 0;
            virtual void RemoveMesh(AcousticMeshHandle mesh) = 0;
            /// Applies mesh changes before the next simulation.
            virtual void CommitScene() = 0;
            /// For debugging: the scene as an OBJ file.
            virtual bool ExportSceneObj(PathView path) const = 0;

            // Sources and listener -----------------------------------------

            virtual AcousticSourceHandle CreateSource(const AcousticSourceSettings& settings) = 0;
            virtual void DestroySource(AcousticSourceHandle source) = 0;
            virtual void SetSourceTransform(AcousticSourceHandle source,
                                            const f32 position[3],
                                            const f32 forward[3])
                = 0;
            virtual void SetListener(const AudioListener& listener) = 0;

            // Simulation ---------------------------------------------------

            /// Occlusion, transmission, air absorption; cheap, every frame.
            virtual void RunDirectSimulation()      = 0;
            /// Reverb impulse responses; expensive, meant for a worker
            /// thread at a lower rate.
            virtual void RunReflectionsSimulation() = 0;
            /// Sound around corners, from baked probe data.
            virtual void RunPathingSimulation()     = 0;

            /// Thread-safe: the latest results for `source`.
            virtual bool SourceResult(AcousticSourceHandle  source,
                                      AcousticSourceResult& out) const
                = 0;

            // Baking -------------------------------------------------------

            virtual AcousticProbeBatchHandle GenerateProbes(const AcousticProbeSettings& settings) = 0;
            virtual void RemoveProbeBatch(AcousticProbeBatchHandle batch) = 0;
            /// Bakes reverb into the probes; blocks, reports 0..1 progress.
            virtual bool BakeReflections(AcousticProbeBatchHandle batch,
                                         void (*progress)(f32 fraction, void* user),
                                         void* user)
                = 0;
            virtual bool BakePathing(AcousticProbeBatchHandle batch,
                                     void (*progress)(f32 fraction, void* user),
                                     void* user)
                = 0;
            virtual bool SaveProbeBatch(AcousticProbeBatchHandle batch,
                                        PathView                 path) const
                = 0;
            virtual AcousticProbeBatchHandle LoadProbeBatch(PathView path) = 0;
        };
    } // namespace Vortex
}
