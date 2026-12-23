/*
 * Created by v1tr10l7 on 18.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System.Runtime.InteropServices;
using Coral.Managed.Interop;

namespace Vortex
{
	/// <summary>Mirrors ScriptRaycastHit in Script/API/Physics.cpp (40 bytes).</summary>
	[StructLayout(LayoutKind.Sequential)]
	public struct RaycastHit
	{
		public ulong ActorID;
		public Vector3 Position;
		public Vector3 Normal;
		public float Distance;
	}

	/// Mirrors ScriptRaycastResult in Script/API/Physics.cpp (48 bytes).
	[StructLayout(LayoutKind.Sequential)]
	internal struct RaycastResult
	{
		public RaycastHit Hit;
		public Bool32 Found;
	}

	public static class Physics
	{
		/// <summary>
		/// Casts a ray into the running scene's physics world. Returns the closest hit within
		/// maxDistance, skipping the actor `ignore` (pass the caster so it doesn't hit itself).
		/// </summary>
		public static bool Raycast(Vector3 origin, Vector3 direction, float maxDistance,
		                           out RaycastHit hit, Actor? ignore = null)
		{
			RaycastResult result = default;
			ulong ignored = ignore is null ? ulong.MaxValue : ignore.ID;
			unsafe { Native.Physics_Raycast(origin, direction, maxDistance, ignored, &result); }
			hit = result.Hit;
			return result.Found;
		}

		public static bool Raycast(Vector3 origin, Vector3 direction, float maxDistance, Actor? ignore = null)
			=> Raycast(origin, direction, maxDistance, out _, ignore);
	}
}
