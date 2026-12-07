/*
 * Created by v1tr10l7 on 05.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */

import Vortex.Core.KnownDirectories;

namespace Vortex::Platform
{
    namespace
    {
        namespace fs           = std::filesystem;
        constexpr usize kCount = static_cast<usize>(KnownDirectory::eCount);
        constexpr i32   kSearchDepth = 4;

        struct State
        {
            Atomic<bool> Initialized = false;

            String       Organization;
            String       Name;
            AppIdentity  App;

            bool         AppendIdentity = true;
            bool         Portable       = false;

            Path         Executable;
            Path         Base[kCount];
            Path         Suffix[kCount];
            Path         Override[kCount];
        };

        State    s_State;

        fs::path ToFs(std::string_view utf8)
        {
            return fs::path(std::u8string_view(
                reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
        }
        fs::path ToFs(PathView path)
        { return ToFs(std::string_view(path.Raw(), path.Size())); }

        Path FromFs(const fs::path& path)
        {
            std::u8string text = path.lexically_normal().u8string();
            // "C:\\Users\\x\\" -> "C:\\Users\\x", but keep "/" and "C:\\".
            while (text.size() > 1
                   && (text.back() == u8'/' || text.back() == u8'\\')
                   && !(text.size() == 3 && text[1] == u8':'))
                text.pop_back();
            return Path(StringView(reinterpret_cast<const char*>(text.data()),
                                   text.size()));
        }
        Path FromUtf8(const std::string& text)
        { return text.empty() ? Path() : FromFs(ToFs(std::string_view(text))); }

        constexpr usize Index(KnownDirectory directory)
        { return static_cast<usize>(directory); }

        /// Directories that get <Organization>/<Name> and suffixes.
        constexpr bool IsPerApp(KnownDirectory directory)
        {
            switch (directory)
            {
                case KnownDirectory::eConfig:
                case KnownDirectory::eData:
                case KnownDirectory::eCache:
                case KnownDirectory::eState:
                case KnownDirectory::eTemp: return true;
                default: return false;
            }
        }

        /// Organization/Name become folder names: one plain component each.
        bool IsSafeComponent(StringView text)
        {
            if (text.Empty() || text == "." || text == "..") return false;
            for (usize i = 0; i < text.Size(); ++i)
            {
                char c = text[i];
                if (c == '/' || c == '\\' || c == ':'
                    || static_cast<u8>(c) < 0x20)
                    return false;
            }
            return true;
        }

        Error ErrorFrom(const std::error_code& code)
        {
            // On Windows, system_category values are Win32 codes; map them
            // to errno like every other ErrorOr in the engine.
            i32 value = code.default_error_condition().value();
            return Error(value != 0 ? value : EIO);
        }

        Path FindInstallRoot(const fs::path& executableDirectory, StringView marker)
        {
            std::error_code ec;
            fs::path markerName = ToFs(std::string_view(marker.Raw(), marker.Size()));
            fs::path directory = executableDirectory;

            for (i32 level = 0; level < kSearchDepth; ++level)
            {
                if (fs::is_regular_file(directory / markerName, ec))
                    return FromFs(directory);
                if (fs::is_directory(directory / "assets", ec))
                    return FromFs(directory);

                fs::path parent = directory.parent_path();
                if (parent == directory) break;
                directory = parent;
            }

            return FromFs(executableDirectory);
        }

        void ApplyOverrides(const KnownDirectoryOverrides& overrides)
        {
            struct Entry 
            {
                KnownDirectory Directory;
                const Path& FromDesc;
                const char* Variable;
                const char* PortableName;
            };

            const Entry entries[] = {
                {KnownDirectory::eConfig, overrides.Config, "VT_CONFIG_DIR", "Config"},
                {KnownDirectory::eData, overrides.Data, "VT_DATA_DIR", "Data"},
                {KnownDirectory::eCache, overrides.Cache, "VT_CACHE_DIR", "Cache"},
                {KnownDirectory::eState, overrides.State, "VT_STATE_DIR", "State"},
                {KnownDirectory::eTemp, overrides.Temp, "VT_TEMP_DIR", nullptr},
            };
 
            const fs::path portableRoot
                = ToFs(PathView(s_State.Base[Index(KnownDirectory::eExecutable)])) / "UserData";
 
            for (const Entry& entry : entries)
            {
                Path& target = s_State.Override[Index(entry.Directory)];
 
                if (!entry.FromDesc.Empty()) target = FromFs(ToFs(PathView(entry.FromDesc)));
                else if (auto value = Detail::GetEnvironment(entry.Variable)) target = FromUtf8(*value);
                else if (s_State.Portable && entry.PortableName)
                    target = FromFs(portableRoot / entry.PortableName);
            }
        }
    }; // namespace

    VT_CORE_API ErrorOr<void>
    InitializeKnownDirectories(const KnownDirectoriesDescriptor& desc)
    {
        // TODO: implement
    }

    VT_CORE_API bool KnownDirectoriesInitialized()
    {
        return s_State.Initialized.Load(MemoryOrder::Acquire);
    }

    VT_CORE_API ErrorOr<Path> KnownDirectoryPath(KnownDirectory directory)
    {
        if (!KnownDirectoriesInitialized())
            return Error(EINVAL);
        if (directory >= KnownDirectory::eCount)
            return Error(EINVAL);

        const Path& base = s_State.Base[Index(directory)];
        if (base.empty()) return Error(ENOTSUP);
        return base;
    }

    VT_CORE_API ErrorOr<Path> AppDirectory(KnownDirectory directory)
    {
        return AppDirectory(directory, s_State.App);
    }

    VT_CORE_API ErrorOr<Path> AppDirectory(KnownDirectory     directory,
                                           const AppIdentity& app)
    {
        // TODO: implement
    }

    VT_CORE_API PathView ExecutablePath()
    {
        return s_State.Executable;
    }

    VT_CORE_API bool IsPortable()
    {
        return s_State.Portable;
    }

    VT_CORE_API void
    SetAndroidDirectories(const AndroidDirectories& directories)
    {
        // TODO: implement
    }

    VT_CORE_API void SetAndroidAssetManager(void* assetManager)
    {
        // TODO: implement
    }

    VT_CORE_API void* AndroidAssetManager()
    {
        // TODO: implement
    }
} // namespace Vortex::Platform
