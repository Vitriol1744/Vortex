/*
 * Created by v1tr10l7 on 19.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>
#include <Vortex/Renderer/RenderTargetWindow.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>
#include <Vortex/Window/Input/KeyCode.hpp>
#include <Vortex/Window/Input/Keyboard.hpp>
#include <Vortex/Window/Input/Mouse.hpp>
#include <Vortex/Window/Input/MouseCode.hpp>
#include <Vortex/Window/Window.hpp>

import Vortex.Reflection.Reflection;
import Vortex.Script.API.Host;

namespace Vortex
{
    /// Mirrors Vortex.CursorMode.
    enum class CursorMode : i32
    {
        eNormal = 0,
        eHidden = 1,
        eLocked = 2,
    };

    template <>
    struct EnumReflection<Input::KeyCode>
    {
        static constexpr const char* Name = "Vortex.KeyCode";
    };
    template <>
    struct EnumReflection<Input::MouseCode>
    {
        static constexpr const char* Name = "Vortex.MouseCode";
    };
    template <>
    struct EnumReflection<CursorMode>
    {
        static constexpr const char* Name = "Vortex.CursorMode";
    };

    namespace ScriptAPI
    {
        using Input::KeyCode;
        using Input::MouseCode;

        namespace
        {
            constexpr usize kKeyCount    = static_cast<usize>(KeyCode::eKeyCount);
            constexpr usize kButtonCount = static_cast<usize>(MouseCode::eButtonCount);

            /// Sampled once per frame (UpdateInputState), so Down/Released
            /// are the same for every script that frame.
            struct InputFrame
            {
                bool Keys[kKeyCount]{};
                bool Buttons[kButtonCount]{};
            };
            InputFrame s_Current;
            InputFrame s_Previous;
            /// What scripts last asked for: the window only knows "locked".
            CursorMode s_CursorMode = CursorMode::eNormal;

            void Sample(InputFrame& frame)
            {
                for (usize i = 0; i < kKeyCount; ++i)
                    frame.Keys[i] = Keyboard::IsKeyPressed(static_cast<KeyCode>(i));
                for (usize i = 0; i < kButtonCount; ++i)
                    frame.Buttons[i] = Mouse::IsButtonPressed(static_cast<MouseCode>(i));
            }

            // Unknown/None (and Unknown = -1 for buttons) pass enum validation
            // but have no slot: they're never pressed.
            bool InRange(KeyCode key) { return static_cast<usize>(key) < kKeyCount; }
            bool InRange(MouseCode button)
            {
                return static_cast<i32>(button) >= 0
                    && static_cast<usize>(button) < kButtonCount;
            }

            Window* FindWindow()
            {
                auto* target = MainWindow();
                return target ? &target->Window() : nullptr;
            }

            // Keys ------------------------------------------------------------

            /// Down right now (the live state, not the frame sample).
            bool IsKeyPressed(KeyCode key) { return Keyboard::IsKeyPressed(key); }
            bool IsKeyHeld(KeyCode key)
            {
                return InRange(key) && s_Current.Keys[static_cast<usize>(key)];
            }
            /// Went down this frame.
            bool IsKeyDown(KeyCode key)
            {
                if (!InRange(key)) return false;
                const usize i = static_cast<usize>(key);
                return s_Current.Keys[i] && !s_Previous.Keys[i];
            }
            /// Went up this frame.
            bool IsKeyReleased(KeyCode key)
            {
                if (!InRange(key)) return false;
                const usize i = static_cast<usize>(key);
                return !s_Current.Keys[i] && s_Previous.Keys[i];
            }

            // Mouse -----------------------------------------------------------

            bool IsMouseButtonPressed(MouseCode button)
            {
                return InRange(button) && Mouse::IsButtonPressed(button);
            }
            bool IsMouseButtonHeld(MouseCode button)
            {
                return InRange(button) && s_Current.Buttons[static_cast<usize>(button)];
            }
            bool IsMouseButtonDown(MouseCode button)
            {
                if (!InRange(button)) return false;
                const usize i = static_cast<usize>(button);
                return s_Current.Buttons[i] && !s_Previous.Buttons[i];
            }
            bool IsMouseButtonReleased(MouseCode button)
            {
                if (!InRange(button)) return false;
                const usize i = static_cast<usize>(button);
                return !s_Current.Buttons[i] && s_Previous.Buttons[i];
            }

            /// Pixels from the main window's top-left, the space
            /// Viewport.Main is reported in.
            Math::Vec2 GetMousePosition()
            {
                const Math::Vec2d position = Mouse::Position();
                return {static_cast<f32>(position.x), static_cast<f32>(position.y)};
            }

            // Cursor ----------------------------------------------------------

            void SetCursorMode(CursorMode mode)
            {
                Window* window = FindWindow();
                VtICallValidateVoid(window, "no main window");

                s_CursorMode = mode;
                window->SetCursorLocked(mode == CursorMode::eLocked);
                // Locking hides the cursor itself; unlocking shows it.
                if (mode == CursorMode::eHidden) window->HideCursor();
            }
            CursorMode GetCursorMode()
            {
                Window* window = FindWindow();
                // Something else (the first-person controller, the host)
                // may have locked or released it since.
                if (window && window->IsCursorLocked()) return CursorMode::eLocked;
                return s_CursorMode == CursorMode::eHidden ? CursorMode::eHidden
                                                           : CursorMode::eNormal;
            }
        } // namespace

        void UpdateInputState()
        {
            s_Previous = s_Current;
            Sample(s_Current);
        }
        void ResetInputState()
        {
            Sample(s_Current);
            s_Previous = s_Current;
        }

        void VT_SCRIPT_API_API RegisterInput()
        {
            Reflection::RegisterEnum<KeyCode>({
                {"Unknown", KeyCode::eUnknown},
                {"None", KeyCode::eNone},
                {"Num0", KeyCode::eNum0},
                {"Num1", KeyCode::eNum1},
                {"Num2", KeyCode::eNum2},
                {"Num3", KeyCode::eNum3},
                {"Num4", KeyCode::eNum4},
                {"Num5", KeyCode::eNum5},
                {"Num6", KeyCode::eNum6},
                {"Num7", KeyCode::eNum7},
                {"Num8", KeyCode::eNum8},
                {"Num9", KeyCode::eNum9},
                {"A", KeyCode::eA},
                {"B", KeyCode::eB},
                {"C", KeyCode::eC},
                {"D", KeyCode::eD},
                {"E", KeyCode::eE},
                {"F", KeyCode::eF},
                {"G", KeyCode::eG},
                {"H", KeyCode::eH},
                {"I", KeyCode::eI},
                {"J", KeyCode::eJ},
                {"K", KeyCode::eK},
                {"L", KeyCode::eL},
                {"M", KeyCode::eM},
                {"N", KeyCode::eN},
                {"O", KeyCode::eO},
                {"P", KeyCode::eP},
                {"Q", KeyCode::eQ},
                {"R", KeyCode::eR},
                {"S", KeyCode::eS},
                {"T", KeyCode::eT},
                {"U", KeyCode::eU},
                {"V", KeyCode::eV},
                {"W", KeyCode::eW},
                {"X", KeyCode::eX},
                {"Y", KeyCode::eY},
                {"Z", KeyCode::eZ},
                {"Tilde", KeyCode::eTilde},
                {"F1", KeyCode::eF1},
                {"F2", KeyCode::eF2},
                {"F3", KeyCode::eF3},
                {"F4", KeyCode::eF4},
                {"F5", KeyCode::eF5},
                {"F6", KeyCode::eF6},
                {"F7", KeyCode::eF7},
                {"F8", KeyCode::eF8},
                {"F9", KeyCode::eF9},
                {"F10", KeyCode::eF10},
                {"F11", KeyCode::eF11},
                {"F12", KeyCode::eF12},
                {"F13", KeyCode::eF13},
                {"F14", KeyCode::eF14},
                {"F15", KeyCode::eF15},
                {"Escape", KeyCode::eEscape},
                {"Backspace", KeyCode::eBackspace},
                {"Tab", KeyCode::eTab},
                {"CapsLock", KeyCode::eCapsLock},
                {"Enter", KeyCode::eEnter},
                {"Return", KeyCode::eReturn},
                {"LShift", KeyCode::eLShift},
                {"RShift", KeyCode::eRShift},
                {"LCtrl", KeyCode::eLCtrl},
                {"RCtrl", KeyCode::eRCtrl},
                {"LAlt", KeyCode::eLAlt},
                {"RAlt", KeyCode::eRAlt},
                {"LSystem", KeyCode::eLSystem},
                {"RSystem", KeyCode::eRSystem},
                {"Space", KeyCode::eSpace},
                {"Hyphen", KeyCode::eHyphen},
                {"Equal", KeyCode::eEqual},
                {"Decimal", KeyCode::eDecimal},
                {"LBracket", KeyCode::eLBracket},
                {"RBracket", KeyCode::eRBracket},
                {"Semicolon", KeyCode::eSemicolon},
                {"Apostrophe", KeyCode::eApostrophe},
                {"Comma", KeyCode::eComma},
                {"Period", KeyCode::ePeriod},
                {"Slash", KeyCode::eSlash},
                {"Backslash", KeyCode::eBackslash},
                {"Up", KeyCode::eUp},
                {"Down", KeyCode::eDown},
                {"Left", KeyCode::eLeft},
                {"Right", KeyCode::eRight},
                {"Numpad0", KeyCode::eNumpad0},
                {"Numpad1", KeyCode::eNumpad1},
                {"Numpad2", KeyCode::eNumpad2},
                {"Numpad3", KeyCode::eNumpad3},
                {"Numpad4", KeyCode::eNumpad4},
                {"Numpad5", KeyCode::eNumpad5},
                {"Numpad6", KeyCode::eNumpad6},
                {"Numpad7", KeyCode::eNumpad7},
                {"Numpad8", KeyCode::eNumpad8},
                {"Numpad9", KeyCode::eNumpad9},
                {"Separator", KeyCode::eSeparator},
                {"Add", KeyCode::eAdd},
                {"Subtract", KeyCode::eSubtract},
                {"Multiply", KeyCode::eMultiply},
                {"Divide", KeyCode::eDivide},
                {"Insert", KeyCode::eInsert},
                {"Delete", KeyCode::eDelete},
                {"PageUp", KeyCode::ePageUp},
                {"PageDown", KeyCode::ePageDown},
                {"Home", KeyCode::eHome},
                {"End", KeyCode::eEnd},
                {"ScrollLock", KeyCode::eScrollLock},
                {"NumLock", KeyCode::eNumLock},
                {"PrintScreen", KeyCode::ePrintScreen},
                {"Pause", KeyCode::ePause},
                {"Menu", KeyCode::eMenu},
            });
            Reflection::RegisterEnum<MouseCode>({
                {"Unknown", MouseCode::eUnknown},
                {"Left", MouseCode::eLeft},
                {"Right", MouseCode::eRight},
                {"Middle", MouseCode::eMiddle},
                {"X1", MouseCode::eX1},
                {"X2", MouseCode::eX2},
                {"X3", MouseCode::eX3},
                {"X4", MouseCode::eX4},
                {"X5", MouseCode::eX5},
            });
            Reflection::RegisterEnum<CursorMode>({
                {"Normal", CursorMode::eNormal},
                {"Hidden", CursorMode::eHidden},
                {"Locked", CursorMode::eLocked},
            });

            Reflection::Register<&IsKeyPressed>("Input.IsKeyPressed", {"key"}, true);
            Reflection::Register<&IsKeyHeld>("Input.IsKeyHeld", {"key"}, true);
            Reflection::Register<&IsKeyDown>("Input.IsKeyDown", {"key"}, true);
            Reflection::Register<&IsKeyReleased>("Input.IsKeyReleased", {"key"}, true);

            Reflection::Register<&IsMouseButtonPressed>("Input.IsMouseButtonPressed", {"button"}, true);
            Reflection::Register<&IsMouseButtonHeld>("Input.IsMouseButtonHeld", {"button"}, true);
            Reflection::Register<&IsMouseButtonDown>("Input.IsMouseButtonDown", {"button"}, true);
            Reflection::Register<&IsMouseButtonReleased>("Input.IsMouseButtonReleased", {"button"}, true);
            Reflection::Register<&GetMousePosition>("Input.GetMousePosition", {}, true);

            Reflection::Register<&SetCursorMode>("Input.SetCursorMode", {"mode"});
            Reflection::Register<&GetCursorMode>("Input.GetCursorMode", {}, true);
        }
    } // namespace ScriptAPI
} // namespace Vortex
