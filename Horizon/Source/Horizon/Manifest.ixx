/*
 * Created by v1tr10l7 on 18.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Prism/Core/Types.hpp>

#include <nlohmann/json.hpp>

export module Horizon.Manifest;

import Prism.Algorithm.Sort;
import Prism.String.Formatter;
import Horizon.Json;
import Horizon.Platform;

/*
 * The release manifest the launcher downloads (see Horizon/Server):
 *
 *   {
 *     "schema": 1,
 *     "releases": [{
 *       "version": "0.2.0", "channel": "stable", "date": "2026-11-18",
 *       "notes": "...",
 *       "components": { "nexus": "0.2.0", "vortex": "0.2.0" },
 *       "artifacts": [{
 *         "platform": "linux-x86_64",
 *         "url": "releases/0.2.0/vortex-0.2.0-linux-x86_64.tar.gz",
 *         "size": 123, "sha256": "...", "executable": "Nexus"
 *       }]
 *     }]
 *   }
 *
 * Relative URLs resolve against the manifest's URL, so the same files work
 * from a local dev server, file://, or real hosting.
 *
 * The release source can also be a GitHub repository, "github:owner/repo" or
 * "https://github.com/owner/repo". Its releases come from GitHub's REST API
 * and are read into the same structures:
 *
 *   tag "nightly"         -> channel "nightly"
 *   other pre-releases    -> channel "preview"
 *   other releases        -> channel "stable" (drafts are skipped)
 *   asset vortex-<version>-<os>-<arch>.tar.gz (or .zip)
 *                         -> an artifact for <os>-<arch>; its "digest"
 *                            (sha256:...) is what the download is checked
 *                            against
 *
 * The version comes from the asset name, since the nightly's tag isn't one.
 * Other assets (the launcher itself, manifest.json) are ignored.
 */
export namespace Horizon
{
    /// The newest schema this launcher understands.
    constexpr int kManifestSchema = 1;

    struct Artifact
    {
        String Platform;
        String Url;
        u64    Size = 0;
        String Sha256;
        /// Relative to the unpacked release root.
        String Executable;
    };

    struct Release
    {
        String           Version;
        String           Channel = "stable";
        String           Date;
        String           Notes;
        String           NexusVersion;
        String           VortexVersion;
        Vector<Artifact> Artifacts;

        bool             IsStable() const { return Channel == "stable"; }
        const Artifact*  ForPlatform(StringView platform) const
        {
            for (const auto& artifact : Artifacts)
                if (artifact.Platform.View() == platform) return &artifact;
            return nullptr;
        }
    };

    struct Manifest
    {
        int             Schema = 0;
        /// Newest first.
        Vector<Release> Releases;
    };

    /// Compares dotted versions numerically ("0.10.0" > "0.9.1"); a
    /// pre-release suffix ("0.2.0-nightly") sorts before the plain version.
    int CompareVersions(StringView a, StringView b)
    {
        // The next numeric part of `v`, consuming it and its dot.
        auto nextPart = [](StringView& v) -> u64
        {
            u64   n = 0;
            usize i = 0;
            for (; i < v.Size() && v[i] != '.'; ++i)
                if (v[i] >= '0' && v[i] <= '9') n = n * 10 + static_cast<u64>(v[i] - '0');
            v = i < v.Size() ? v.Substr(i + 1) : StringView();
            return n;
        };
        auto splitSuffix = [](StringView& v) -> StringView
        {
            usize dash = v.Find('-');
            if (dash == StringView::NPos) return {};
            StringView suffix = v.Substr(dash);
            v                 = v.Substr(0, dash);
            return suffix;
        };

        StringView sa = splitSuffix(a), sb = splitSuffix(b);
        while (!a.Empty() || !b.Empty())
        {
            u64 x = nextPart(a), y = nextPart(b);
            if (x != y) return x < y ? -1 : 1;
        }
        if (sa.Empty() != sb.Empty()) return sa.Empty() ? 1 : -1;
        int order = sa.Compare(sb);
        return order < 0 ? -1 : order > 0 ? 1 : 0;
    }

    /// `relative` against the URL of the document that named it.
    String ResolveUrl(StringView base, StringView relative)
    {
        if (relative.Find("://") != StringView::NPos) return String(relative);
        usize scheme = base.Find("://");
        if (relative.StartsWith('/'))
        {
            // Absolute path: keep scheme://host.
            if (scheme == StringView::NPos) return String(relative);
            usize pathStart = base.Find('/', scheme + 3);
            return Format("{}{}", base.Substr(0, pathStart), relative);
        }
        usize slash = base.FindLastOf('/');
        if (slash == StringView::NPos || (scheme != StringView::NPos && slash < scheme + 3))
            return Format("{}/{}", base, relative);
        return Format("{}{}", base.Substr(0, slash + 1), relative);
    }

    /// Newest first.
    void SortReleases(Vector<Release>& releases)
    {
        Prism::Sort(releases.begin(), releases.end(),
                    [](const Release& a, const Release& b)
                    { return CompareVersions(a.Version, b.Version) > 0; });
    }

    Optional<Manifest> ParseManifest(StringView text, StringView manifestUrl, String& error)
    {
        Json::Value root = Json::Parse(text);
        if (root.is_discarded() || !root.is_object())
        {
            error = "The manifest isn't valid JSON";
            return NullOpt;
        }

        Manifest manifest;
        manifest.Schema = Json::Get(root, "schema", 0);
        if (manifest.Schema < 1 || manifest.Schema > kManifestSchema)
        {
            error = Format("Unsupported manifest schema {} (this launcher reads up to {}); "
                           "update Horizon",
                           manifest.Schema, kManifestSchema);
            return NullOpt;
        }

        for (const auto& entry : Json::GetArray(root, "releases"))
        {
            if (!entry.is_object() || !entry.contains("version")) continue;
            Release release;
            release.Version       = Json::GetString(entry, "version");
            release.Channel       = Json::GetString(entry, "channel", "stable");
            release.Date          = Json::GetString(entry, "date");
            release.Notes         = Json::GetString(entry, "notes");
            const auto& parts     = Json::GetObject(entry, "components");
            release.NexusVersion  = Json::GetString(parts, "nexus", release.Version);
            release.VortexVersion = Json::GetString(parts, "vortex", release.Version);

            for (const auto& a : Json::GetArray(entry, "artifacts"))
            {
                if (!a.is_object() || !a.contains("url")) continue;
                Artifact artifact;
                artifact.Platform   = Json::GetString(a, "platform");
                artifact.Url        = ResolveUrl(manifestUrl, Json::GetString(a, "url"));
                artifact.Size       = Json::Get(a, "size", u64{0});
                artifact.Sha256     = Json::GetString(a, "sha256");
                artifact.Executable = Json::GetString(a, "executable");
                release.Artifacts.PushBack(Move(artifact));
            }
            manifest.Releases.PushBack(Move(release));
        }

        SortReleases(manifest.Releases);
        return manifest;
    }

    /// "owner/repo" when `source` names a GitHub repository
    /// ("github:owner/repo", "https://github.com/owner/repo"), else empty.
    String GitHubRepository(StringView source)
    {
        StringView repository;
        if (source.StartsWith("github:")) repository = source.Substr(7);
        else if (source.StartsWith("https://github.com/")) repository = source.Substr(19);
        else return String();
        while (repository.EndsWith('/')) repository.RemoveSuffix(1);
        if (repository.EndsWith(".git")) repository.RemoveSuffix(4);

        // Exactly owner/repo: a deeper github.com URL (a release asset, a
        // manifest.json) is a plain manifest URL.
        usize slash = repository.Find('/');
        if (slash == StringView::NPos || slash == 0 || slash + 1 == repository.Size()
            || repository.Find('/', slash + 1) != StringView::NPos)
            return String();
        return String(repository);
    }

    /// What to download for `source`: GitHub's release list for a
    /// repository, the source itself for a manifest URL.
    String ReleaseListUrl(StringView source)
    {
        String repository = GitHubRepository(source);
        if (repository.Empty()) return String(source);
        return Format("https://api.github.com/repos/{}/releases?per_page=100", repository);
    }

    /// Why downloading `source`'s release list failed, in words.
    String ReleaseListError(StringView source, long status, StringView error)
    {
        String repository = GitHubRepository(source);
        if (!repository.Empty())
        {
            if (status == 403 || status == 429)
                return "GitHub's rate limit was reached (60 requests an hour per "
                       "address without signing in); try again later";
            if (status == 404)
                return Format("There's no public GitHub repository '{}'", repository);
        }
        return Format("Can't download the release list: {}", error);
    }

    Optional<Manifest> ParseGitHubReleases(StringView text, String& error)
    {
        Json::Value root = Json::Parse(text);
        if (root.is_object() && root.contains("message"))
        {
            error = Format("GitHub: {}", Json::GetString(root, "message"));
            return NullOpt;
        }
        if (root.is_discarded() || !root.is_array())
        {
            error = "GitHub's release list isn't valid JSON";
            return NullOpt;
        }

        struct ArtifactName
        {
            StringView Version;
            StringView Platform;
        };
        // vortex-<version>-<os>-<arch>.tar.gz (or .zip). The version may
        // itself contain dashes (0.3.0-nightly.202612050003); the platform is
        // the last two parts.
        auto parseArtifactName = [](StringView name) -> Optional<ArtifactName>
        {
            if (!name.StartsWith("vortex-")) return NullOpt;
            name.RemovePrefix(7);
            if (name.EndsWith(".tar.gz")) name.RemoveSuffix(7);
            else if (name.EndsWith(".zip")) name.RemoveSuffix(4);
            else return NullOpt;

            usize arch = name.RFind('-');
            if (arch == StringView::NPos || arch == 0) return NullOpt;
            usize os = name.RFind('-', arch - 1);
            if (os == StringView::NPos || os == 0) return NullOpt;
            return ArtifactName{name.Substr(0, os), name.Substr(os + 1)};
        };

        Manifest manifest;
        manifest.Schema = kManifestSchema;
        for (const auto& entry : root)
        {
            if (!entry.is_object() || Json::Get(entry, "draft", false)) continue;

            Release release;
            String  tag     = Json::GetString(entry, "tag_name");
            release.Channel = tag == "nightly"                         ? "nightly"
                            : Json::Get(entry, "prerelease", false) ? "preview"
                                                                     : "stable";
            String published = Json::GetString(entry, "published_at");
            release.Date     = String(published.View().Substr(0, 10));
            release.Notes    = Json::GetString(entry, "body");

            for (const auto& asset : Json::GetArray(entry, "assets"))
            {
                String name   = Json::GetString(asset, "name");
                auto   parsed = parseArtifactName(name.View());
                if (!parsed) continue;

                StringView digest = {};
                String     field  = Json::GetString(asset, "digest");
                if (field.View().StartsWith("sha256:")) digest = field.View().Substr(7);

                Artifact artifact;
                artifact.Platform   = String(parsed->Platform);
                artifact.Url        = Json::GetString(asset, "browser_download_url");
                artifact.Size       = Json::Get(asset, "size", u64{0});
                artifact.Sha256     = String(digest);
                artifact.Executable = parsed->Platform.StartsWith("windows") ? "Nexus.exe"
                                                                              : "Nexus";
                release.Version     = String(parsed->Version);
                release.Artifacts.PushBack(Move(artifact));
            }
            if (release.Artifacts.Empty()) continue;
            release.NexusVersion  = release.Version;
            release.VortexVersion = release.Version;
            manifest.Releases.PushBack(Move(release));
        }

        SortReleases(manifest.Releases);
        return manifest;
    }

    /// Parses what ReleaseListUrl(`source`) returned.
    Optional<Manifest> ParseReleaseList(StringView text, StringView source, String& error)
    {
        if (!GitHubRepository(source).Empty()) return ParseGitHubReleases(text, error);
        return ParseManifest(text, source, error);
    }
} // namespace Horizon
