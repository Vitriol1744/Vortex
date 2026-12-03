# Third-Party Notices

Vortex itself is licensed under the [MIT License](LICENSE). It bundles or links
the third-party components below, each under its own license. The full license
text of each one is in its directory under `Vortex-Engine/vendor/`. Binary
distributions (the editor, the launcher, shipped games) must include these
notices.

| Component | License | License file |
|---|---|---|
| [android_native_app_glue](https://android.googlesource.com/platform/development/) | Apache-2.0 | header of `android_native_app_glue/android_native_app_glue.c` |
| [assimp](https://github.com/assimp/assimp) | BSD-3-Clause | `assimp/LICENSE` |
| [Coral](https://github.com/StudioCherno/Coral) | MIT | `Coral/LICENSE` |
| [DirectXShaderCompiler](https://github.com/microsoft/DirectXShaderCompiler) | NCSA (University of Illinois/LLVM) | `directxshadercompiler/LICENSE.TXT` |
| [EnTT](https://github.com/skypjack/entt) | MIT | `entt/LICENSE` |
| [{fmt}](https://github.com/fmtlib/fmt) | MIT | `fmt/LICENSE` |
| [GLFW](https://github.com/glfw/glfw) | Zlib | `glfw/LICENSE.md` |
| [GLM](https://github.com/g-truc/glm) | MIT (or Happy Bunny) | `glm/copying.txt` |
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT | `imgui/LICENSE.txt` |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | MIT | `ImGuizmo/LICENSE` |
| [nlohmann/json](https://github.com/nlohmann/json) | MIT | `json/LICENSE.MIT` |
| [magic_enum](https://github.com/Neargye/magic_enum) | MIT | `magic_enum/LICENSE` |
| [miniaudio](https://github.com/mackron/miniaudio) | Public Domain (Unlicense) or MIT-0 | `miniaudio/LICENSE` |
| [nativefiledialog-extended](https://github.com/btzy/nativefiledialog-extended) | Zlib | `nativefiledialog-extended/LICENSE` |
| [OpenAL Soft](https://github.com/kcat/openal-soft) | LGPL-2.0-or-later | `openal-soft/COPYING` |
| [PhysX](https://github.com/NVIDIA-Omniverse/PhysX) | BSD-3-Clause | `PhysX/LICENSE.md` |
| [Prism](https://github.com/CryptixOS/Prism) | GPL-2.0-or-later | `Prism/LICENSE` |
| [reflect-cpp](https://github.com/getml/reflect-cpp) | MIT | `reflect-cpp/LICENSE` |
| [shaderc](https://github.com/google/shaderc) | Apache-2.0 | `shaderc/LICENSE` |
| [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) | Apache-2.0 | `SPIRV-Cross/LICENSE` |
| [SPIRV-Reflect](https://github.com/KhronosGroup/SPIRV-Reflect) | Apache-2.0 | `SPIRV-Reflect/LICENSE` |
| [Steam Audio](https://github.com/ValveSoftware/steam-audio) (optional, `VT_ENABLE_STEAM_AUDIO`) | Apache-2.0 | downloaded into `build/_deps/steamaudio-src/` (`THIRDPARTY.md` there) |
| [stb](https://github.com/nothings/stb) | MIT or Public Domain | end of each header in `stb/include/` |
| [Tracy](https://github.com/wolfpld/tracy) | BSD-3-Clause | `tracy/LICENSE` |
| [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers) | Apache-2.0 | SPDX headers in `vulkan/vulkan/` |
| [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | MIT | `VulkanMemoryAllocator/LICENSE.txt` |
| [wayland-protocols](https://gitlab.freedesktop.org/wayland/wayland-protocols) | MIT | header of each `.xml` in `wayland-protocols/` |

`Vortex-Android/gradlew` and `gradlew.bat` are the Gradle wrapper scripts
(Apache-2.0).

FMOD Studio (optional, `VT_ENABLE_FMOD`) is proprietary and is never
distributed with Vortex. Each developer downloads it under FMOD's own license
(https://www.fmod.com/licensing), which also governs shipping it in a game.

> **Note:** Prism is currently GPL-2.0-or-later. Any binary that links it is
> covered by the GPL, whatever Vortex's own license says, until Prism is
> relicensed.
