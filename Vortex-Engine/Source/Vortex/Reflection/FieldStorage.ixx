/*
 * Created by v1tr10l7 on 24.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Reflection/Export.hpp>

export module Vortex.Reflection.FieldStorage;

import Prism.Containers.Span;
import Prism.String.String;
import Prism.String.StringView;

import Vortex.Reflection.Reflection;

/*
 * Where a script field's value lives, for ReadValue/WriteValue. A backend
 * whose objects keep fields in memory (C#, native C++) implements this and
 * gets the ScriptValue conversion for free
 */
export extern "C++"
{
    namespace Vortex 
    {
        class FieldStorage 
        {
            public:
                virtual ~FieldStorage() = default;

                virtual bool ReadBytes(const FieldInfo&, Span<u8> out) const = 0;
                virtual bool WriteBytes(const FieldInfo&, Span<const u8> in) = 0;

                virtual bool ReadString(const FieldInfo&, String& out) const = 0;
                virtual bool WriteString(const FieldInfo&, StringView in) = 0;

                virtual usize BoolSize() const { return 1; }
        };

        namespace Reflection
        {
            VT_REFLECTION_API bool ReadValue(const FieldStorage&, const FieldInfo& field, ScriptValue& out);
            VT_REFLECTION_API bool WriteValue(FieldStorage&, const FieldInfo& field, const ScriptValue& out);
        };
    };
}
