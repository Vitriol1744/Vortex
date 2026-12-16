/*
 * Created by v1tr10l7 on 01.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <Vortex/Core/Core.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Scene.hpp>

/*
 * Helpers for internal calls: the C++ functions C# calls through the
 * `delegate* unmanaged` fields of Vortex.Native
 * (Vortex-ScriptCore/Source/Native, one partial file per domain).
 *
 * Everything an internal call receives comes from a script, so a bad value is
 * a script bug, not an engine bug. Never assert or crash on it: the Validate
 * macros log which call failed (and why) and return early, so the editor
 * keeps running. Asserts stay for the engine's own invariants.
 *
 * `ret` is what the call returns when a check fails: leave it empty in a
 * function returning void, pass `{}` (or a specific value such as `false`)
 * otherwise. The checks stay in Dist builds; only the log line goes away.
 */

/// Registers `fn` under the C# field of the same name, so the two names
/// can't drift apart. Call between loading the core assembly and
/// UploadInternalCalls(), and again after every reload: a fresh assembly
/// has every function pointer null.
#define VtICallRegister(assembly, fn)                                          \
    (assembly).AddInternalCall("Vortex.Native", #fn,                            \
                               reinterpret_cast<void*>(&fn))
#define VtICallRegisterNativeThunk(assembly, fn)                                          \
    (assembly).AddInternalCall("Vortex.Native", #fn,                            \
                               reinterpret_cast<void*>(fn))

/// The base check: if `condition` is false, logs `<function>: <message>` and
/// returns `ret`. The message takes Format arguments.
#define VtICallValidate(condition, ret, ...)                                   \
    do                                                                         \
    {                                                                          \
        if (!(condition))                                                      \
        {                                                                      \
            VtCoreErrorTag("Script", "{}: {}", __func__, Format(__VA_ARGS__)); \
            return ret;                                                        \
        }                                                                      \
    } while (false)

/// VtICallValidate for functions returning void.
#define VtICallValidateVoid(condition, ...)                                    \
    VtICallValidate(condition, /*void*/, __VA_ARGS__)

/// Pointers from C#: out parameters, pinned arrays, structs passed by pointer.
#define VtICallValidatePointer(ptr, ret)                                       \
    VtICallValidate((ptr) != nullptr, ret, "'{}' is null", #ptr)
#define VtICallValidatePointerVoid(ptr) VtICallValidatePointer(ptr, /*void*/)

/// Declares `Scene* var`, the active scene. There's none outside Play (or
/// after Stop), when a script may still call in, e.g. from a finalizer.
#define VtICallGetScene(var, ret)                                              \
    Scene* var = Scene::Active();                                              \
    VtICallValidate(var, ret, "no active scene")

/// Declares `Actor var` for an actor ID from C# (a ulong) and checks that it
/// still exists: scripts can keep the ID of an actor that was destroyed.
/// Also declares `var##Scene`.
#define VtICallGetActor(var, id, ret)                                          \
    VtICallGetScene(var##Scene, ret);                                          \
    Actor var{static_cast<entt::entity>(id), *var##Scene};                     \
    VtICallValidate(var##Scene->Registry().valid(var), ret,                    \
                    "actor {} doesn't exist", id)

/// Declares `T& var`, component T of actor `id`. Also declares `var##Actor`
/// (and `var##ActorScene`).
#define VtICallGetComponent(T, var, id, ret)                                   \
    VtICallGetActor(var##Actor, id, ret);                                      \
    VtICallValidate(var##Actor.HasComponent<T>(), ret,                         \
                    "actor '{}' has no component '{}'", var##Actor.Name(), #T); \
    T& var = var##Actor.GetComponent<T>()

/// Enums from C# can hold any value of their underlying type: checks
/// 0 <= value < max. Compared as i64, which also avoids an always-true
/// `>= 0` for unsigned enums.
#define VtICallValidateEnum(value, max, ret)                                   \
    VtICallValidate(static_cast<i64>(value) >= 0                               \
                        && static_cast<i64>(value) < static_cast<i64>(max),    \
                    ret, "'{}' is out of range ({})", #value,                  \
                    static_cast<i64>(value))
