/*
 * Created by v1tr10l7 on 21.10.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System;
using System.Collections.Generic;
using Coral.Managed.Interop;

namespace Vortex
{
	// [EditorAssignable]
	public class Actor : IEquatable<Actor>
	{
		public event Action<Actor>? DestroyedEvent;
        private static readonly Dictionary<Type, uint> s_ComponentIds = new();
        private static class ComponentId<T> where T : Component 
        {
            public static readonly uint Value = LookupComponentId(typeof(T));
        }
        private static unsafe uint LookupComponentId(Type type)
        {
            if (s_ComponentIds.TryGetValue(type, out uint id))
                return id;
            Span<byte> utf8 = NativeStringView.Encode(type.Name, stackalloc byte[NativeStringView.StackLimit]);
            fixed (byte* data = utf8)
                Native.Actor_GetComponentTypeID(new NativeStringView(data, utf8.Length), &id);
            s_ComponentIds[type] = id;
            return id;
        }

		private Dictionary<Type, Component> m_ComponentCache = new Dictionary<Type, Component>();

		protected Actor() { ID = 0; }

		internal Actor(ulong id)
		{
			ID = id;
		}

		public readonly ulong ID;
		public string Tag => GetComponent<TagComponent>()?.Tag ?? "";
		private TransformComponent m_TransformComponent;

		protected virtual void OnCreate() { }
		protected virtual void OnStart() { }
		protected virtual void OnUpdate(float ts) { }
		protected virtual void OnDestroy() { }

        public TransformComponent Transform
		{
			get
			{
				if (m_TransformComponent == null)
					m_TransformComponent = GetComponent<TransformComponent>();

				return m_TransformComponent;
			}
		}

		public Vector3 Translation
		{
			get => Transform.Translation;
			set => Transform.Translation = value;
		}

		public Vector3 Rotation
		{
			get => Transform.Rotation;
			set => Transform.Rotation = value;
		}

		public Quaternion RotationQuat
		{
			get => Transform.RotationQuat;
			set => Transform.RotationQuat = value;
		}

		public Vector3 Scale
		{
			get => Transform.Scale;
			set => Transform.Scale = value;
		}
		public void SetRotation(Quaternion rotation)
		{
			GetComponent<TransformComponent>()?.SetRotation(rotation);
		}

        public T? CreateComponent<T>() where T : Component, new()
		{
			if (HasComponent<T>())
				return GetComponent<T>();

			unsafe { Native.Actor_CreateComponent(ID, ComponentId<T>.Value); }
			var component = new T { Actor = this };
			m_ComponentCache.Add(typeof(T), component);
			return component;
		}

		public bool HasComponent<T>() where T : Component
		{
            bool has = false;
			unsafe { Native.Actor_HasComponent(ID, ComponentId<T>.Value, &has); }
            return has;
		}

		public bool HasComponent(Type type)
		{
            bool has = false;
			unsafe { Native.Actor_HasComponent(ID, LookupComponentId(type), &has); }
            return has;
		}

		public T? GetComponent<T>() where T : Component, new()
		{
			Type componentType = typeof(T);

			if (!HasComponent<T>())
			{
				m_ComponentCache.Remove(componentType);
				return null;
			}

			if (!m_ComponentCache.ContainsKey(componentType))
			{
				var component = new T { Actor = this };
				m_ComponentCache.Add(componentType, component);
				return component;
			}

			return m_ComponentCache[componentType] as T;
		}

		public bool RemoveComponent<T>() where T : Component
		{
			unsafe { Native.Actor_RemoveComponent(ID, ComponentId<T>.Value); }

			m_ComponentCache.Remove(typeof(T));

			return true;
		}


		public override bool Equals(object? obj) => obj is Actor other && Equals(other);

		public bool Equals(Actor? other)
		{
			if (other is null)
				return false;

			if (ReferenceEquals(this, other))
				return true;

			return ID == other.ID;
		}

		private static bool IsValid(Actor? entity)
		{
			if (entity is null) 
				return false;
			
            bool valid = false;
			unsafe { Native.Scene_IsActorValid(entity.ID, &valid); }
            return valid;
		}

		public override int GetHashCode() => (int)ID;

		public static bool operator ==(Actor? entityA, Actor? entityB) => entityA is null ? entityB is null : entityA.Equals(entityB);
		public static bool operator !=(Actor? entityA, Actor? entityB) => !(entityA == entityB);
		
		public static implicit operator bool(Actor entity) => IsValid(entity);

	}
}
