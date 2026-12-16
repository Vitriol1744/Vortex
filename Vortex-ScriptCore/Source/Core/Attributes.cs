/*
 * Created by v1tr10l7 on 09.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System;

namespace Vortex
{
    /// <summary>Serialize (and show in the inspector) a private/protected field.
    /// public fields are serialized by default; use [NonSerialized] to opt them out.</summary>
    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class SerializeFieldAttribute : Attribute { }

    /// <summary>Field was renamed: also accept the old name when loading scenes/prefabs.</summary>
    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class FormerlySerializedAsAttribute : Attribute
    {
        public string OldName { get; }
        public FormerlySerializedAsAttribute(string oldName) => OldName = oldName;
    }

    /// <summary>Serialized but not shown in the inspector.</summary>
    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class HideInInspectorAttribute : Attribute { }

    /// <summary>Show a slider and clamp the value (int and float fields).</summary>
    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class RangeAttribute : Attribute
    {
        public float Min { get; }
        public float Max { get; }
        public RangeAttribute(float min, float max) { Min = min; Max = max; }
    }

    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class TooltipAttribute : Attribute
    {
        public string Text { get; }
        public TooltipAttribute(string text) => Text = text;
    }

    /// <summary>Bold label + separator drawn above the field.</summary>
    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class HeaderAttribute : Attribute
    {
        public string Text { get; }
        public HeaderAttribute(string text) => Text = text;
    }

    /// <summary>Vertical gap (pixels) above the field.</summary>
    [AttributeUsage(AttributeTargets.Field, Inherited = true, AllowMultiple = false)]
    public sealed class SpaceAttribute : Attribute
    {
        public float Height { get; }
        public SpaceAttribute(float height = 8f) => Height = height;
    }

    /// <summary>Adding this script automatically adds the listed components (native or script),
    /// and those components can't be removed while this one exists.</summary>
    [AttributeUsage(AttributeTargets.Class, Inherited = true, AllowMultiple = true)]
    public sealed class RequireComponentAttribute : Attribute
    {
        public Type[] Types { get; }
        public RequireComponentAttribute(params Type[] types) => Types = types;
    }

    /// <summary>Only one instance of this script (or a subclass) per entity.</summary>
    [AttributeUsage(AttributeTargets.Class, Inherited = true, AllowMultiple = false)]
    public sealed class DisallowMultipleComponentAttribute : Attribute { }

    /// <summary>OnCreate/OnUpdate/OnDestroy also run in the editor when not playing.
    /// Not inherited on purpose (same as Unity): each class must opt in explicitly.</summary>
    [AttributeUsage(AttributeTargets.Class, Inherited = false, AllowMultiple = false)]
    public sealed class ExecuteInEditModeAttribute : Attribute { }

    /// <summary>Lower runs first. Default 0. Ties keep creation order.</summary>
    [AttributeUsage(AttributeTargets.Class, Inherited = true, AllowMultiple = false)]
    public sealed class ExecutionOrderAttribute : Attribute
    {
        public int Order { get; }
        public ExecutionOrderAttribute(int order) => Order = order;
    }

    /// <summary>Path in the "Add Component" menu, e.g. "Gameplay/Player Controller". Empty string hides it.</summary>
    [AttributeUsage(AttributeTargets.Class, Inherited = false, AllowMultiple = false)]
    public sealed class AddComponentMenuAttribute : Attribute
    {
        public string MenuPath { get; }
        public AddComponentMenuAttribute(string menuPath) => MenuPath = menuPath;
    }

    /// <summary>Adds an entry to the component's right-click menu in the inspector.
    /// The method must be parameterless; it may be private.</summary>
    [AttributeUsage(AttributeTargets.Method, Inherited = true, AllowMultiple = false)]
    public sealed class ContextMenuAttribute : Attribute
    {
        public string Label { get; }
        public ContextMenuAttribute(string label) => Label = label;
    }
}
