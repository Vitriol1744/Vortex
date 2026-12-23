/*
 * Created by v1tr10l7 on 23.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Math/Matrix.hpp>
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Prism.Containers.Span;
import Vortex.Reflection.Reflection;

namespace Vortex::ScriptAPI
{
    namespace
    {
        // Quads stay on the scene until it's rendered (a batch made here
        // would be dropped): every view draws them with the sprites.

        void DrawQuad(Mat4 transform, Math::Vec4 color)
        {
            VtICallGetScene(scene, );
            scene->SubmitQuad(transform, color);
        }

        /// One call for many quads: the spans are read in place.
        void DrawQuads(Span<const Mat4> transforms, Span<const Math::Vec4> colors)
        {
            VtICallValidateVoid(transforms.Size() == colors.Size(),
                                "{} transforms but {} colors", transforms.Size(),
                                colors.Size());
            if (transforms.Empty()) return;
            VtICallGetScene(scene, );
            for (usize i = 0; i < transforms.Size(); ++i)
                scene->SubmitQuad(transforms[i], colors[i]);
        }
    } // namespace

    void VT_SCRIPT_API_API RegisterRenderer2D()
    {
        Reflection::Register<&DrawQuad>("Renderer2D.DrawQuad", {"transform", "color"});
        Reflection::Register<&DrawQuads>("Renderer2D.DrawQuads", {"transforms", "colors"});
    }
} // namespace Vortex::ScriptAPI
