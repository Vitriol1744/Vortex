# Vortex Engine

[![Release](https://github.com/Vitriol1744/Vortex/actions/workflows/release.yml/badge.svg)](https://github.com/Vitriol1744/Vortex/actions/workflows/release.yml)

# Screenshot
More screenshots are in [Meta/screenshots](./Meta/screenshots/).
<img src="./Meta/screenshots/sponza.png">
![til](https://raw.githubusercontent.com/Vitriol1744/Vortex/master/Meta/gifs/sponza.gif)

A game engine written in C++23 (named modules) on top of Vulkan, with an
editor (Nexus), C# scripting and a launcher (Horizon). It's a hobby project:
things move fast and break sometimes.

## Trying it out

There's no stable release yet. Every push to `master` builds a fresh editor
and launcher and publishes them as the
[nightly release](https://github.com/Vitriol1744/Vortex/releases/tag/nightly).

The easy way is the launcher, Horizon. It downloads the editor for you,
tells you when there's a newer nightly, and keeps your projects in one list:

```sh
tar xf horizon-*-linux-x86_64.tar.gz
cd horizon-*/
./Horizon
```

Or grab the editor directly:

```sh
tar xf vortex-*-linux-x86_64.tar.gz
cd vortex-*/
./Nexus
```

You need an up to date x86_64 Linux (it's built on Arch, so an older glibc
won't do), a Vulkan driver and the .NET 10 SDK for scripting.

## Building

Linux is the main platform. Install the toolchain and libraries; on Arch:

```sh
sudo pacman -S base-devel git clang lld cmake ninja python ccache dotnet-sdk \
    vulkan-headers vulkan-icd-loader vulkan-validation-layers curl zlib \
    libx11 libxcb libxkbcommon wayland wayland-protocols gtk3
```

Other distros need the same things under their own names. Clang has to be
recent enough for C++ modules (20+), and CMake 3.28 or newer.

Then clone with the submodules, fetch shaderc's own dependencies and build:

```sh
git clone --recursive https://github.com/Vitriol1744/Vortex.git
cd Vortex
(cd Vortex-Engine/vendor/shaderc && ./utils/git-sync-deps)
dotnet build Vortex-ScriptCore/Vortex-ScriptCore.csproj
././Meta/build.sh debug -r
```

`./Meta/build.sh` picks the compiler, caches with ccache when it's installed and sizes
the job count by your RAM. A few useful variants:

```sh
././Meta/build.sh release -t Nexus     # only the editor
././Meta/build.sh release --install    # self-contained editor in dist/Release
././Meta/build.sh web -r               # WebAssembly build, served on :8080
././Meta/build.sh --help
```

Binaries end up in `bin/<Config>/`.

## Platforms

| Platform | State |
|---|---|
| Linux (Wayland, X11) | Main target, used every day |
| Windows | Window backend exists (GLFW), not built regularly |
| Android | Builds; work in progress |
| Web | Builds; can't render until there's a WebGPU backend |

## Repository layout

| Directory | What's in it |
|---|---|
| `Vortex-Engine/` | The engine: core, renderer, scene, physics, audio, scripting host |
| `Nexus/` | The editor |
| `Vortex-ScriptCore/` | C# side of the scripting API |
| `Horizon/` | Launcher and its release server |
| `Sandbox/` | Test project |
| `Vortex-Android/` | Gradle project for Android |
| `assets/` | Shaders, editor resources, project templates |

## Dependencies

Everything except the Vulkan loader, system libraries and .NET is a submodule
under `Vortex-Engine/vendor/` and gets built with the engine.

| Library | Used for |
|---|---|
| Prism | Containers, strings, filesystem and other basics, in place of most of the STL |
| Vulkan Memory Allocator | GPU memory allocation in the Vulkan backend |
| shaderc | Compiling GLSL and HLSL shaders to SPIR-V at runtime (hot reload included) |
| SPIRV-Cross | Reading descriptor bindings back out of compiled shaders |
| GLM | Math |
| EnTT | Entity-component storage behind scenes |
| PhysX | Rigid-body physics |
| miniaudio | Audio playback and mixing |
| Coral | Hosting .NET for C# scripting |
| assimp | Importing meshes (glTF, FBX, OBJ...) |
| stb_image | Loading textures and HDR environment maps |
| nlohmann/json | Project files, scenes, editor settings |
| Dear ImGui | Editor UI |
| ImGuizmo | Transform gizmos in the editor viewport |
| nativefiledialog-extended | Native open/save dialogs |
| GLFW | Window and input on Windows (Linux uses X11/Wayland directly) |
| Tracy | Profiling (`VT_ENABLE_PROFILING`) |
| Vulkan headers, wayland-protocols, android_native_app_glue | Platform glue |

Optional: Steam Audio for spatial audio (`VT_ENABLE_STEAM_AUDIO`, downloaded
at configure time) and FMOD (`VT_ENABLE_FMOD`, which you download yourself
under FMOD's license).

## Credits

Vortex is written by v1tr10l7. It wouldn't exist without these projects and
the people behind them:

- [Prism](https://github.com/CryptixOS/Prism) by v1tr10l7 and the CryptixOS
  contributors. The utility library shared with the CryptixOS kernel.
- [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator)
  by AMD (GPUOpen). Memory allocation library for Vulkan.
- [shaderc](https://github.com/google/shaderc) by Google. Shader compiler
  library built around Khronos' glslang and SPIRV-Tools.
- [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) by the Khronos
  Group (originally Hans-Kristian Arntzen). SPIR-V parsing, reflection and
  cross-compilation.
- [GLM](https://github.com/g-truc/glm) by Christophe Riccio (G-Truc). Header-only
  math library modelled on GLSL.
- [EnTT](https://github.com/skypjack/entt) by Michele Caini (skypjack).
  Header-only entity-component system.
- [PhysX](https://github.com/NVIDIA-Omniverse/PhysX) by NVIDIA. Real-time
  physics SDK.
- [miniaudio](https://github.com/mackron/miniaudio) by David Reid (mackron).
  Single-file audio playback and capture library.
- [Coral](https://github.com/StudioCherno/Coral) by Studio Cherno. C++ / .NET
  interop for hosting the CoreCLR runtime.
- [assimp](https://github.com/assimp/assimp) by the assimp team. Imports
  40-odd 3D model formats into one in-memory format.
- [stb](https://github.com/nothings/stb) by Sean Barrett. Single-file public
  domain libraries; Vortex uses stb_image.
- [nlohmann/json](https://github.com/nlohmann/json) by Niels Lohmann. JSON for
  modern C++.
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut.
  Immediate-mode GUI library.
- [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) by Cédric Guillemet.
  Gizmos and widgets for Dear ImGui.
- [nativefiledialog-extended](https://github.com/btzy/nativefiledialog-extended)
  by Bernard Teo (btzy). Native file dialogs for Windows, macOS and Linux.
- [GLFW](https://github.com/glfw/glfw) by Camilla Löwy, Marcus Geelnard and
  contributors. Window, context and input library.
- [Tracy](https://github.com/wolfpld/tracy) by Bartosz Taudul (wolfpld).
  Frame profiler with nanosecond resolution.
- [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) by the
  Khronos Group.
- [wayland-protocols](https://gitlab.freedesktop.org/wayland/wayland-protocols)
  by freedesktop.org.
- android_native_app_glue from the Android Open Source Project.
- [Steam Audio](https://github.com/ValveSoftware/steam-audio) by Valve
  (optional). Spatial audio and acoustics.

Licenses for all of these are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Releases

Every push to `master` replaces the
[nightly](https://github.com/Vitriol1744/Vortex/releases/tag/nightly). A
version gets its own release by pushing a tag:

```sh
git tag v0.3.0 && git push origin v0.3.0       # stable
git tag v0.4.0-rc1 && git push origin v0.4.0-rc1   # preview
```

Horizon reads the list straight from GitHub, so a new release shows up there
as soon as the workflow finishes.

## Roadmap

https://trello.com/b/NwfDrxwK/vortex-engine

## License

Vortex is licensed under the [MIT License](LICENSE). Third-party components
keep their own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Note that Prism is currently GPL-2.0-or-later, so binaries that link it fall
under the GPL until it's relicensed.
