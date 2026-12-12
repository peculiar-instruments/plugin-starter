#!/usr/bin/env bash
# The iteration loop on Linux: incremental Release build of the VST3 and the tests in
# build-linux (inside the build container, with ccache), run only the given test tags, then
# install the VST3 on the synth box. Full suites, the Standalone and the .deb are not built.
#
#   scripts/quick-vst3.sh [test tags] [ssh host] [user on host]
#   defaults:             "[midi],[sync],[thread]"  synth  synth
#
# The image must have ccache (packaging/linux/Containerfile); rebuild it with
#   podman build -t time-looper-build -f packaging/linux/Containerfile packaging/linux
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ "${1:-}" == "--inside-container" ]]; then
    TAGS="$2"
    WEB=JUCE/modules/juce_gui_extra/native/juce_WebBrowserComponent_linux.cpp
    # As build-deb.sh: JUCE opens WebKit by its runtime library names for this build only.
    cp "$WEB" build-linux.web.orig
    trap 'cp build-linux.web.orig "$WEB"; rm -f build-linux.web.orig' EXIT
    sed -i 's/"libgtk-3\.so"/"libgtk-3.so.0"/; s/"libglib-2\.0\.so"/"libglib-2.0.so.0"/; s/"libwebkit2gtk-4\.1\.so"/"libwebkit2gtk-4.1.so.0"/; s/"libjavascriptcoregtk-4\.1\.so"/"libjavascriptcoregtk-4.1.so.0"/; s/"libsoup-3\.0\.so"/"libsoup-3.0.so.0"/' "$WEB"
    CC=clang CXX=clang++ cmake -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache . > /dev/null
    cmake --build build-linux --target Pamplejuce_VST3 Tests
    ./build-linux/Tests "$TAGS"
    VERSION=$(tr -d '[:space:]' < VERSION)
    tar -C build-linux/Pamplejuce_artefacts/Release/VST3 -czf "build-linux/time-looper-${VERSION}-vst3-linux.tar.gz" "Time Looper.vst3"
    exit 0
fi

TAGS="${1:-[midi],[sync],[thread]}"
HOST="${2:-synth}"
USER_ON_HOST="${3:-synth}"
CACHE="$HOME/.cache/ccache-time-looper"
mkdir -p "$CACHE"
podman run --rm --userns=keep-id -e HOME=/tmp -e CCACHE_DIR=/ccache \
    -v "$CACHE":/ccache:Z -v "$PWD":/src:Z -w /src \
    time-looper-build ./scripts/quick-vst3.sh --inside-container "$TAGS"
packaging/linux/install-vst3.sh "$HOST" "$USER_ON_HOST"
