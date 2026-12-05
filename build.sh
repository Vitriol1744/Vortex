#!/usr/bin/env bash
#
# Created by v1tr10l7 on 15.11.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
# Builds Vortex for the host (CMake + Ninja), Android (Gradle) or the web
# browser (Emscripten + CMake + Ninja).
#
#   ./build.sh                      host, Debug, into build/
#   ./build.sh release              host, Release, into build-release/
#   ./build.sh --run                build, then run Nexus
#   ./build.sh release --install    build, then install a self-contained
#                                   editor into dist/Release/ (see --prefix)
#   ./build.sh android              Android debug APK (gradlew assembleDebug)
#   ./build.sh android release      Android release APK
#   ./build.sh android --install    build and install on a connected device
#   ./build.sh web                  WebAssembly, Debug, into build-web/
#   ./build.sh web release --run    build, then serve bin/Web/Release/ locally
#   ./build.sh --clean ...          wipe the build directory first
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

usage() {
    sed -n '/^# Builds/,/^set -euo/p' "${BASH_SOURCE[0]}" | sed '$d; s/^# \{0,1\}//'
    cat <<'EOF'
Options:
  host | android | web    platform (default: host)
  debug | release | relwithdebinfo | minsizerel
                          configuration (default: debug)
  -c, --clean             remove the build directory before building
  -r, --run               host: run Nexus after building; web: serve it on
                          http://localhost:8080 (with the COOP/COEP headers
                          threads need)
  -i, --install           host: install Nexus (or Horizon, with -t Horizon),
                          its libraries and assets into one directory
                          (cmake --install);
                          android: install the APK on a connected device
  -p, --prefix DIR        host: where --install puts it
                          (default: dist/<Config>, dist/Horizon-<Config>)
  -j, --jobs N            parallel jobs (host default: by RAM, ~1.5GB a job;
                          android default: gradle's own choice)
  -t, --target NAME       host/web: build only this CMake target (e.g. Nexus)
  -v, --verbose           print every compile/link command
  -D NAME=VALUE           host/web: set a CMake cache variable
                          (e.g. -DVT_RELEASE_LOGGING=ON)
  -h, --help              show this help
Anything after `--` is passed to the underlying build tool.
EOF
}

platform=host
config=debug
clean=0
run=0
install=0
jobs=""
target=""
prefix=""
verbose=0
passthrough=()
defines=()

while (($#)); do
    case "$1" in
        host | linux | windows | android) platform="$1" ;;
        web | wasm | emscripten | browser) platform=web ;;
        debug | release | relwithdebinfo | minsizerel) config="$1" ;;
        -c | --clean) clean=1 ;;
        -r | --run) run=1 ;;
        -i | --install) install=1 ;;
        -j | --jobs) jobs="${2:?--jobs needs a number}"; shift ;;
        -j*) jobs="${1#-j}" ;;
        -t | --target) target="${2:?--target needs a name}"; shift ;;
        -p | --prefix) prefix="${2:?--prefix needs a directory}"; install=1; shift ;;
        -v | --verbose) verbose=1 ;;
        -D) defines+=("-D${2:?-D needs NAME=VALUE}"); shift ;;
        -D*) defines+=("$1") ;;
        -h | --help) usage; exit 0 ;;
        --) shift; passthrough=("$@"); break ;;
        *) echo "build.sh: unknown argument '$1' (see --help)" >&2; exit 2 ;;
    esac
    shift
done
[[ "$platform" == linux || "$platform" == windows ]] && platform=host

# Colours only on a terminal.
if [[ -t 1 ]]; then
    c_blue=$'\033[1;34m' c_green=$'\033[1;32m' c_red=$'\033[1;31m'
    c_dim=$'\033[2m' c_off=$'\033[0m'
else
    c_blue="" c_green="" c_red="" c_dim="" c_off=""
fi
log() { printf '%s==>%s %s\n' "$c_blue" "$c_off" "$*"; }

started=$SECONDS
step="starting"
# Report the result however the script ends: set -e exits on the first
# failing command, which otherwise leaves only the tool's own errors.
on_exit() {
    local status=$?
    local took=$((SECONDS - started))
    if ((status != 0)); then
        printf '\n%sBUILD FAILED%s while %s (exit %d, after %dm%02ds).\n' \
            "$c_red" "$c_off" "$step" "$status" $((took / 60)) $((took % 60)) >&2
        [[ "$step" == "checking the outputs" ]] ||
            printf 'The first error above is the one to fix; rerun with -v to see the full commands.\n' >&2
    fi
}
trap on_exit EXIT

# Size of a file, human-readable.
size_of() { du -h --apparent-size "$1" 2>/dev/null | cut -f1; }

# Lists the outputs that exist, marking the ones this run produced. Needs
# `build_start` (an epoch time from before the build) set by the caller.
report_outputs() {
    local file any=0 fresh=0
    for file in "$@"; do
        [[ -e "$file" ]] || continue
        any=1
        local when note
        when=$(stat -c %Y "$file")
        if ((when >= build_start)); then
            note="${c_green}new${c_off}"; fresh=1
        else
            note="${c_dim}unchanged, $(date -d "@$when" '+%b %d %H:%M')${c_off}"
        fi
        printf '      %-60s %6s  %s\n' "${file#"$ROOT"/}" "$(size_of "$file")" "$note"
    done
    ((any)) || printf '      %s(none of the expected outputs exist)%s\n' "$c_red" "$c_off"
    ((fresh)) || ! ((any)) || printf '      %sNothing needed rebuilding: everything was already up to date.%s\n' "$c_dim" "$c_off"
}

# Final banner. $1 = what was built, the rest = the expected output files.
# The build tool succeeding isn't enough: if none of the outputs exist, say so
# (and fail, unless -t picked a target that doesn't produce them).
report_success() {
    local what="$1"; shift
    local took=$((SECONDS - started)) file found=0
    for file in "$@"; do [[ -e "$file" ]] && found=1; done
    if ((found)); then
        printf '\n%sBUILD SUCCEEDED%s: %s in %dm%02ds.\n' "$c_green" "$c_off" "$what" \
            $((took / 60)) $((took % 60))
        printf '  Outputs:\n'
        report_outputs "$@"
        return 0
    fi
    printf '\n%sBUILD FINISHED, BUT NOTHING WAS PRODUCED%s: %s in %dm%02ds.\n' \
        "$c_red" "$c_off" "$what" $((took / 60)) $((took % 60))
    printf '  Expected (none exist):\n'
    for file in "$@"; do printf '      %s\n' "${file#"$ROOT"/}"; done
    if [[ -n "$target" ]]; then
        printf '  (-t %s may not build these; that can be fine.)\n' "$target"
        return 0
    fi
    step="checking the outputs"
    exit 1
}

build_android() {
    local project="$ROOT/Vortex-Android"
    local variant
    variant="$(tr '[:lower:]' '[:upper:]' <<<"${config:0:1}")${config:1}"
    # Gradle only has Debug and Release variants.
    [[ "$variant" == Debug || "$variant" == Release ]] || variant=Release

    local task="assemble$variant"
    ((install)) && task="install$variant"

    local args=("$task")
    ((clean)) && args=(clean "${args[@]}")
    [[ -n "$jobs" ]] && args+=("--max-workers=$jobs")

    ((verbose)) && args+=(--info)

    log "Android $variant: ./gradlew ${args[*]} ${passthrough[*]}"
    step="running gradle ($task)"
    build_start=$(date +%s)
    cd "$project"
    ./gradlew "${args[@]}" "${passthrough[@]}"

    local lower="${variant,,}"
    shopt -s nullglob
    report_success "Android $variant APK" "$project"/app/build/outputs/apk/"$lower"/*.apk
    ((install)) && printf '  Installed on the connected device.\n'
    return 0
}

cmake_build_type() {
    case "$config" in
        debug) echo Debug ;;
        release) echo Release ;;
        relwithdebinfo) echo RelWithDebInfo ;;
        minsizerel) echo MinSizeRel ;;
    esac
}

# Ninja's default (cores + 2) runs out of memory here: a clang job that pulls
# in vulkan.hpp and Prism's BMIs, under ASan, can take ~1.5GB. Cap the jobs by
# RAM unless the caller chose a number.
default_jobs() {
    if [[ -z "$jobs" && -r /proc/meminfo ]]; then
        local mem_kb cores
        mem_kb=$(awk '/^MemTotal:/ { print $2 }' /proc/meminfo)
        cores=$(nproc)
        jobs=$((mem_kb / (1536 * 1024)))
        ((jobs < 1)) && jobs=1
        ((jobs > cores)) && jobs=$cores
    fi
    # The test above is false on most machines; don't let it become the
    # function's status, or set -e ends the script here.
    return 0
}

# Configure when there's no usable build system yet: the first time, or after
# a configure that failed partway (which leaves CMakeCache.txt but no
# build.ninja behind).
needs_configure() { [[ ! -f "$1/build.ninja" ]]; }

run_cmake_build() {
    ((verbose)) && args+=(--verbose)
    log "Building ($1) with $jobs job(s): cmake ${args[*]} ${passthrough[*]}"
    step="building ($1)"
    build_start=$(date +%s)
    if ((${#passthrough[@]})); then
        cmake "${args[@]}" -- "${passthrough[@]}"
    else
        cmake "${args[@]}"
    fi
}

build_web() {
    local build_type
    build_type="$(cmake_build_type)"
    local build_dir="$ROOT/build-web"
    [[ "$config" != debug ]] && build_dir="$ROOT/build-web-$config"

    if ! command -v emcmake >/dev/null; then
        echo "build.sh: emcmake not found; install Emscripten (emsdk, or" \
            "pacman -S emscripten) and put it on PATH" >&2
        exit 1
    fi

    if ((clean)) && [[ -d "$build_dir" ]]; then
        log "Removing $build_dir"
        rm -rf "$build_dir"
    fi

    if needs_configure "$build_dir"; then
        [[ -f "$build_dir/CMakeCache.txt" ]] &&
            log "$build_dir has no build.ninja (the last configure failed?); configuring again"
        local configure=(-S "$ROOT" -B "$build_dir" -G Ninja
            -DCMAKE_BUILD_TYPE="$build_type")
        # C++20 modules need clang-scan-deps, and it must be the one from
        # Emscripten's own LLVM: CMake looks next to em++ and doesn't find it.
        local llvm_root scan_deps
        llvm_root="$(em-config LLVM_ROOT 2>/dev/null || true)"
        scan_deps="$llvm_root/clang-scan-deps"
        if [[ -x "$scan_deps" ]]; then
            configure+=(-DCMAKE_CXX_COMPILER_CLANG_SCAN_DEPS="$scan_deps")
        else
            echo "build.sh: warning: no clang-scan-deps in '$llvm_root';" \
                "module scanning may pick up a mismatched host one" >&2
        fi
        configure+=("${defines[@]}")
        log "Configuring web ($build_type): emcmake cmake ${configure[*]}"
        step="configuring (web, $build_type)"
        emcmake cmake "${configure[@]}"
    elif ((${#defines[@]})); then
        log "Setting ${defines[*]} in $build_dir"
        step="configuring (web, $build_type)"
        cmake -B "$build_dir" "${defines[@]}"
    else
        log "Already configured: $build_dir (use --clean to start over)"
    fi

    default_jobs
    local args=(--build "$build_dir")
    [[ -n "$target" ]] && args+=(--target "$target")
    [[ -n "$jobs" ]] && args+=(--parallel "$jobs")
    run_cmake_build "web, $build_type"

    local out="$ROOT/bin/Web"
    [[ "$build_type" != Debug ]] && out="$ROOT/bin/Web/$build_type"
    report_success "web $build_type${target:+ (target $target)}" \
        "$out"/Nexus.{html,js,wasm,data}
    if ((run)); then
        step="serving $out"
        log "Serving $out on http://localhost:8080/Nexus.html"
        # std::thread on the web needs SharedArrayBuffer, which browsers only
        # enable for cross-origin isolated pages.
        exec python3 -c '
import functools, http.server, sys
class H(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map,
                      ".wasm": "application/wasm", ".js": "text/javascript"}
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cache-Control", "no-store")
        super().end_headers()
http.server.ThreadingHTTPServer(("127.0.0.1", 8080),
    functools.partial(H, directory=sys.argv[1])).serve_forever()
' "$out"
    fi
    printf '  Open it in a browser: ./build.sh web%s --run  (serves http://localhost:8080/Nexus.html)\n' \
        "$([[ $config != debug ]] && echo " $config")"
    printf '  %s(file:// won'"'"'t work: threads need the COOP/COEP headers --run sends)%s\n' "$c_dim" "$c_off"
}

build_host() {
    local build_type
    build_type="$(cmake_build_type)"
    # Debug keeps the existing build/ directory; other configs get their own.
    local build_dir="$ROOT/build"
    [[ "$config" != debug ]] && build_dir="$ROOT/build-$config"

    if ((clean)) && [[ -d "$build_dir" ]]; then
        log "Removing $build_dir"
        rm -rf "$build_dir"
    fi

    if needs_configure "$build_dir"; then
        [[ -f "$build_dir/CMakeCache.txt" ]] &&
            log "$build_dir has no build.ninja (the last configure failed?); configuring again"
        local configure=(-S "$ROOT" -B "$build_dir" -G Ninja
            -DCMAKE_BUILD_TYPE="$build_type")
        # Vortex's C++20 modules are built and tested with clang.
        if command -v clang++ >/dev/null; then
            configure+=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++)
        fi
        if command -v ccache >/dev/null; then
            configure+=(-DCMAKE_C_COMPILER_LAUNCHER=ccache
                -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
        fi
        configure+=("${defines[@]}")
        log "Configuring ($build_type): cmake ${configure[*]}"
        step="configuring ($build_type)"
        cmake "${configure[@]}"
    elif ((${#defines[@]})); then
        log "Setting ${defines[*]} in $build_dir"
        step="configuring ($build_type)"
        cmake -B "$build_dir" "${defines[@]}"
    else
        log "Already configured: $build_dir (use --clean to start over)"
    fi

    default_jobs

    local args=(--build "$build_dir")
    [[ -n "$target" ]] && args+=(--target "$target")
    [[ -n "$jobs" ]] && args+=(--parallel "$jobs")

    run_cmake_build "$build_type"

    # Debug builds go to bin/, the others to bin/<Config>/; the engine's
    # shared libraries stay in the build directory's bin/ (found via RUNPATH).
    local out="$ROOT/bin"
    [[ "$build_type" != Debug ]] && out="$ROOT/bin/$build_type"
    report_success "host $build_type${target:+ (target $target)}" \
        "$out/Nexus" "$out/Horizon"
    shopt -s nullglob
    local libs=("$build_dir"/bin/*.so)
    shopt -u nullglob
    ((${#libs[@]})) && printf '      %s+ %d engine shared libraries in %s/ (Nexus finds them by RUNPATH)%s\n' \
        "$c_dim" "${#libs[@]}" "${build_dir#"$ROOT"/}/bin" "$c_off"

    if ((install)); then
        # Only the application's own component: the vendored libraries'
        # install rules (headers, CMake packages) aren't part of it. Nexus
        # unless the target is Horizon.
        local component=Nexus default_prefix="$ROOT/dist/$build_type"
        if [[ "$target" == Horizon ]]; then
            component=Horizon default_prefix="$ROOT/dist/Horizon-$build_type"
        fi
        local destination
        destination="$(realpath -m "${prefix:-$default_prefix}")"
        log "Installing $component into $destination"
        step="installing $component into $destination"
        cmake --install "$build_dir" --component "$component" --prefix "$destination"
        printf '  Installed: %s  (run it from there: cd %q && ./%s)\n' \
            "$destination" "$destination" "$component"
        ((run)) || return 0
    fi

    local nexus="./bin/Nexus"
    [[ "$build_type" != Debug ]] && nexus="./bin/$build_type/Nexus"
    if ((run)); then
        # Nexus loads assets/ and editorPreferences.json relative to the cwd.
        log "Running $nexus"
        step="running $nexus"
        cd "$ROOT"
        exec "$nexus"
    fi
    printf '  Run it from the repo root: %s  (or ./build.sh%s --run)\n' "$nexus" \
        "$([[ $config != debug ]] && echo " $config")"
}

log "Vortex: platform=$platform config=$config${target:+ target=$target}${jobs:+ jobs=$jobs}"
case "$platform" in
    android) build_android ;;
    web) build_web ;;
    host) build_host ;;
esac
