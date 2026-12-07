/*
 * Created by v1tr10l7 on 05.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Export.hpp>
#include <Vortex/Core/Platform.hpp>
#include <Vortex/Core/Types.hpp>

export module Vortex.Core.KnownDirectories;

import Prism.Core.Error;
import Prism.String.StringView;
import Prism.Utility.Path;
import Prism.Utility.PathView;

/**
 * This code handles initialization of known platform directory paths,
 * NOTE(v1tr10l7): IOS, OS X and Web are currently not supported, but included for completeness
 *
 *   eExecutable   Windows  GetModuleFileNameW
 *                 Linux    /proc/self/exe
 *                 macOS    _NSGetExecutablePath
 *                 Android  ApplicationInfo.nativeLibraryDir
 *                 iOS      NSBundle.mainBundle.executablePath
 *                 Web      -
 *
 *   eInstallRoot  Windows  executable dir, walk up to InstallMarker
 *                 Linux    executable dir, walk up to InstallMarker
 *                 macOS    <bundle>/Contents/Resources (unbundled: as Linux)
 *                 Android  -  (APK assets: use AndroidAssetBackend)
 *                 iOS      NSBundle.mainBundle.resourcePath (read-only)
 *                 Web      /assets  (MEMFS, emcc --preload-file)
 *
 *   eHome         Windows  %USERPROFILE%
 *                 Linux    $HOME
 *                 macOS    $HOME
 *                 Android  -
 *                 iOS      <sandbox>
 *                 Web      -
 *
 *   eConfig       Windows  %APPDATA%\<app>
 *                 Linux    ($XDG_CONFIG_HOME|~/.config)/<app>
 *                 macOS    ~/Library/Application Support/<app>/Config
 *                 Android  <filesDir>/Config
 *                 iOS      <sandbox>/Library/Application Support/Config
 *                 Web      /persistent/Config  (IDBFS)
 *
 *   eData         Windows  %LOCALAPPDATA%\<app>
 *                 Linux    ($XDG_DATA_HOME|~/.local/share)/<app>
 *                 macOS    ~/Library/Application Support/<app>
 *                 Android  <filesDir>
 *                 iOS      <sandbox>/Library/Application Support
 *                 Web      /persistent/Data  (IDBFS)
 *
 *   eCache        Windows  %LOCALAPPDATA%\<app>\Cache
 *                 Linux    ($XDG_CACHE_HOME|~/.cache)/<app>
 *                 macOS    ~/Library/Caches/<app>
 *                 Android  <cacheDir>          (OS may purge)
 *                 iOS      <sandbox>/Library/Caches  (OS may purge)
 *                 Web      /persistent/Cache  (IDBFS)
 *
 *   eState        Windows  %LOCALAPPDATA%\<app>\State
 *                 Linux    ($XDG_STATE_HOME|~/.local/state)/<app>
 *                 macOS    ~/Library/Logs/<app>
 *                 Android  <filesDir>/State
 *                 iOS      <sandbox>/Library/Application Support/State
 *                 Web      /state  (MEMFS, lost on reload)
 *
 *   eTemp         Windows  GetTempPath2W\<app>-<pid>
 *                 Linux    ($TMPDIR|/tmp)/<app>-<pid>
 *                 macOS    $TMPDIR/<app>-<pid>  (per-user, from confstr)
 *                 Android  <cacheDir>/Temp
 *                 iOS      <sandbox>/tmp
 *                 Web      /tmp  (MEMFS)
 *
 *   eDocuments    Windows  FOLDERID_Documents
 *                 Linux    XDG_DOCUMENTS_DIR|~/Documents  (user-dirs.dirs)
 *                 macOS    ~/Documents
 *                 Android  -  (needs the Storage Access Framework)
 *                 iOS      <sandbox>/Documents  (shown in Files if
 *                          UIFileSharingEnabled)
 *                 Web      -  (use browser downloads)
 *
 *   ePictures     Windows  FOLDERID_Pictures
 *                 Linux    XDG_PICTURES_DIR|~/Pictures
 *                 macOS    ~/Pictures
 *                 Android  getExternalFilesDir(DIRECTORY_PICTURES)
 *                          (app-private; the gallery needs MediaStore)
 *                 iOS      -  (use PHPhotoLibrary)
 *                 Web      -
 *
 *   eDesktop      Windows  FOLDERID_Desktop
 *                 Linux    XDG_DESKTOP_DIR|~/Desktop
 *                 macOS    ~/Desktop
 *                 Android  -
 *                 iOS      -
 *                 Web      -
 *
 * NOTE(v1tr10l7): Web: /persistent is IDBFS, so it must be loaded with FS.syncfs(true)
 * before InitializeKnownDirectories, and saved with FS.syncfs(false) after
 * writes. TODO(v1tr10l7): Filesystem::Initialize should do both. (WasmFS + OPFS can replace IDBFS
 * later.)
 */

export namespace Vortex::Platform 
{
    enum class KnownDirectory : u8
    {
        // Directory of the currently running executable
        eExecutable,
        // Engine install root
        eInstallRoot,
        eHome,
        // Small user-editable settings
        eConfig,
        // Machine-local persistent data
        eData,
        eCache,
        // Logs, crash dumps, history
        eState,
        // Per-process scratch, cleaned on shutdown
        eTemp,
        eDocuments,
        ePictures,
        eDesktop,

        eCount,
    };

    struct AppIdentity
    {
        StringView Organization = ""_sv;
        StringView Name = ""_sv;
    };

    struct KnownDirectoryOverrides
    {
        Path Config;
        Path Data;
        Path Cache;
        Path State;
        Path Temp;
        // Keep everything under <executable>/UserData (USB-stick builds).
        // Also enabled automatically by a 'portable' file next to the binary.
        bool Portable = false;
    };

    struct KnownDirectoriesDescriptor
    {
        AppIdentity             App;
        KnownDirectoryOverrides Overrides;
        StringView              InstallMarker = ".vortex-install";
    };

    /// Must run first. On Android, SetAndroidDirectories() must run before it.
    VT_CORE_API ErrorOr<void>      InitializeKnownDirectories(const KnownDirectoriesDescriptor& desc);
    VT_CORE_API bool               KnownDirectoriesInitialized();

    /// OS base directory, without the app subfolder.
    VT_CORE_API ErrorOr<Path>      KnownDirectoryPath(KnownDirectory directory);
    /// <base>/<Organization>/<Name>, created on first request.
    VT_CORE_API ErrorOr<Path>      AppDirectory(KnownDirectory directory);
    /// Same, for another identity (Horizon locating Nexus' config, etc.).
    VT_CORE_API ErrorOr<Path>      AppDirectory(KnownDirectory directory, const AppIdentity& app);

    VT_CORE_API const AppIdentity& CurrentApp();
    VT_CORE_API PathView           ExecutablePath();
    VT_CORE_API bool               IsPortable();

    #ifdef VT_PLATFORM_ANDROID
    /// Java can't be queried from native code, so VortexActivity passes these
    /// through JNI before the engine starts.
    struct AndroidDirectories
    {
        /// Context.getFilesDir()
        Path Files;         
        /// Context.getCacheDir()
        Path Cache;         
        /// Context.getExternalFilesDir(null), may be empty
        Path ExternalFiles; 
        // Context.getObbDir(), may be empty
        Path Obb;           
    };

    VT_CORE_API void  SetAndroidDirectories(const AndroidDirectories& directories);
    /// AAssetManager* from AAssetManager_fromJava; used by AndroidAssetBackend.
    VT_CORE_API void  SetAndroidAssetManager(void* assetManager);
    VT_CORE_API void* AndroidAssetManager();
#endif
}; // namespace Vortex::Platform
