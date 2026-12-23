/*
 * Created by v1tr10l7 on 13.10.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
namespace Vortex
{
    public enum CursorMode
    {
        Normal = 0,
        Hidden = 1,
        Locked = 2
    }

    public static class Input
    {
        public static bool IsKeyPressed(KeyCode keycode)
        {
            bool result = false;
            unsafe { Native.Input_IsKeyPressed(keycode, &result); }
            return result;
        }

        public static bool IsKeyHeld(KeyCode keycode)
        {
            bool result = false;
            unsafe { Native.Input_IsKeyHeld(keycode, &result); }
            return result;
        }

        public static bool IsKeyDown(KeyCode keycode)
        {
            bool result = false;
            unsafe { Native.Input_IsKeyDown(keycode, &result); }
            return result;
        }

        public static bool IsKeyReleased(KeyCode keycode)
        {
            bool result = false;
            unsafe { Native.Input_IsKeyReleased(keycode, &result); }
            return result;
        }

        public static bool IsMouseButtonPressed(MouseCode button)
        {
            bool result = false;
            unsafe { Native.Input_IsMouseButtonPressed(button, &result); }
            return result;
        }

        public static bool IsMouseButtonHeld(MouseCode button)
        {
            bool result = false;
            unsafe { Native.Input_IsMouseButtonHeld(button, &result); }
            return result;
        }

        public static bool IsMouseButtonDown(MouseCode button)
        {
            bool result = false;
            unsafe { Native.Input_IsMouseButtonDown(button, &result); }
            return result;
        }

        public static bool IsMouseButtonReleased(MouseCode button)
        {
            bool result = false;
            unsafe { Native.Input_IsMouseButtonReleased(button, &result); }
            return result;
        }

        public static Vector2 GetMousePosition()
        {
            Vector2 position;
            unsafe { Native.Input_GetMousePosition(&position); }
            return position;
        }

        public static void SetCursorMode(CursorMode mode)
        {
            unsafe { Native.Input_SetCursorMode(mode); }
        }

        public static CursorMode GetCursorMode()
        {
            CursorMode result = CursorMode.Normal;
            unsafe { Native.Input_GetCursorMode(&result); }
            return result;
        }
    }
}
