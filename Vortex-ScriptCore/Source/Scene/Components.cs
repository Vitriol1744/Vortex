/*
 * Created by v1tr10l7 on 21.10.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System;
using Coral.Managed.Interop;
using System.Runtime.InteropServices;

namespace Vortex
{
    public abstract class Component
    {
        public Actor Actor { get; internal set; }
    }

    public class TagComponent : Component
    {
        public string Tag
        {
            get
            {
                unsafe
                {
                    NativeStringView tag;
                    Native.TagComponent_GetTag(Actor.ID, &tag);
                    return tag.ToString();
                }
            }
            set
            {
                unsafe
                {
                    Span<byte> utf8 = NativeStringView.Encode(value, stackalloc byte[NativeStringView.StackLimit]);
                    fixed (byte* data = utf8)
                        Native.TagComponent_SetTag(Actor.ID, new NativeStringView(data, utf8.Length));
                }
            }
        }
    }

	public enum ProjectionType : uint
	{
		Orthographic = 0,
		Perspective = 1,
	}

	// Must match the C++ CameraData (Script/API/Components/Camera.cpp) field for field.
	[StructLayout(LayoutKind.Sequential)]
	internal struct CameraData
	{
		public ProjectionType Projection;
		public float FieldOfView;
		public float PerspectiveNear;
		public float PerspectiveFar;
		public float OrthographicSize;
		public float OrthographicNear;
		public float OrthographicFar;
		public Bool32 Primary;
		public Bool32 FixedAspectRatio;
		public float AspectRatio;
	}

	/// <summary>
	/// A view into the scene, looking down -Z from the actor. The Primary one
	/// is what the game renders through.
	/// </summary>
	public class CameraComponent : Component
	{
		private CameraData Data
		{
			get
			{
				CameraData data = default;
				unsafe { Native.CameraComponent_GetData(Actor.ID, &data); }
				return data;
			}
			set
			{
				unsafe { Native.CameraComponent_SetData(Actor.ID, &value); }
			}
		}

		// Each setter reads the whole camera, changes one field and writes it back.
		public ProjectionType Projection { get => Data.Projection; set { var d = Data; d.Projection = value; Data = d; } }
		/// <summary>Vertical, in degrees.</summary>
		public float FieldOfView { get => Data.FieldOfView; set { var d = Data; d.FieldOfView = value; Data = d; } }
		public float PerspectiveNear { get => Data.PerspectiveNear; set { var d = Data; d.PerspectiveNear = value; Data = d; } }
		public float PerspectiveFar { get => Data.PerspectiveFar; set { var d = Data; d.PerspectiveFar = value; Data = d; } }
		/// <summary>World units from the bottom to the top of the view.</summary>
		public float OrthographicSize { get => Data.OrthographicSize; set { var d = Data; d.OrthographicSize = value; Data = d; } }
		public float OrthographicNear { get => Data.OrthographicNear; set { var d = Data; d.OrthographicNear = value; Data = d; } }
		public float OrthographicFar { get => Data.OrthographicFar; set { var d = Data; d.OrthographicFar = value; Data = d; } }
		public bool Primary { get => Data.Primary; set { var d = Data; d.Primary = value; Data = d; } }
		/// <summary>Keep AspectRatio instead of following the viewport's shape.</summary>
		public bool FixedAspectRatio { get => Data.FixedAspectRatio; set { var d = Data; d.FixedAspectRatio = value; Data = d; } }
		public float AspectRatio { get => Data.AspectRatio; set { var d = Data; d.AspectRatio = value; Data = d; } }
	}

	public class TransformComponent : Component
	{
		public Transform LocalTransform
		{
			get
			{
				unsafe
				{
					Transform transform;
					Native.TransformComponent_GetTransform(Actor.ID, &transform);
					return transform;
				}
			}

			set
			{
				unsafe { Native.TransformComponent_SetTransform(Actor.ID, &value); }
			}
		}

		// public Transform WorldTransform
		// {
		// 	get
		// 	{
		// 		Transform result;
		// 		unsafe { Native.TransformComponent_GetWorldSpaceTransform(Actor.ID, &result); }
		// 		return result;
		// 	}
		// }

		public Vector3 Translation
		{
			get
			{
				Vector3 result;
				unsafe { Native.TransformComponent_GetTranslation(Actor.ID, &result); }
				return result;
			}

			set
			{
				unsafe { Native.TransformComponent_SetTranslation(Actor.ID, value); }
			}
		}

		public Vector3 Rotation
		{
			get
			{
				Vector3 result;
				unsafe { Native.TransformComponent_GetRotation(Actor.ID, &result); }
				return result;
			}

			set
			{
				unsafe { Native.TransformComponent_SetRotation(Actor.ID, value); }
			}
		}

		public Quaternion RotationQuat
		{
			get
			{
				Quaternion result;
				unsafe { Native.TransformComponent_GetRotationQuat(Actor.ID, &result); }
				return result;
			}

			set
			{
				unsafe { Native.TransformComponent_SetRotationQuat(Actor.ID, value); }
			}
		}

		public Vector3 Scale
		{
			get
			{
				Vector3 result;
				unsafe { Native.TransformComponent_GetScale(Actor.ID, &result); }
				return result;
			}

			set
			{
				unsafe { Native.TransformComponent_SetScale(Actor.ID, value); }
			}
		}

		public Matrix4 TransformMatrix
		{
			get
			{
				Matrix4 result;
				unsafe { Native.TransformComponent_GetTransformMatrix(Actor.ID, &result); }
				return result;
			}

			set
			{
				unsafe { Native.TransformComponent_SetTransformMatrix(Actor.ID, &value); }
			}
		}

		public void SetRotation(Quaternion rotation)
		{
			unsafe { Native.TransformComponent_SetRotationQuat(Actor.ID, rotation); }
		}
	}
}

namespace Vortex
{
	public enum ForceMode
	{
		/// <summary>Continuous force (mass * distance / time^2), applied over the next frame.</summary>
		Force = 0,
		/// <summary>Instant change in momentum (mass * distance / time).</summary>
		Impulse = 1,
	}

	/// <summary>
	/// The actor's physics body. Changes reach the simulation on its next step.
	/// </summary>
	public class RigidBodyComponent : Component
	{
		public Vector3 LinearVelocity
		{
			get
			{
				Vector3 result;
				unsafe { Native.RigidBodyComponent_GetLinearVelocity(Actor.ID, &result); }
				return result;
			}

			set
			{
				unsafe { Native.RigidBodyComponent_SetLinearVelocity(Actor.ID, &value); }
			}
		}

		public void AddForce(Vector3 force, ForceMode mode = ForceMode.Force)
		{
			unsafe { Native.RigidBodyComponent_AddForce(Actor.ID, &force, mode); }
		}

		public void AddImpulse(Vector3 impulse) => AddForce(impulse, ForceMode.Impulse);
	}

	public class BoxColliderComponent : Component { }

	public class SphereColliderComponent : Component { }
}
