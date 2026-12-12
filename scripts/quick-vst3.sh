#!/usr/bin/env bash
# The iteration loop: incremental Release build of the VST3 (and Tests) in build-linux, then
# only the tests for one tag. Under 2 minutes for a one-file change. Then scripts/install.sh.
#
#   scripts/quick-vst3.sh [tag]      default "[midi]"
#
# No full suites, Standalone or .deb here: scripts/full-test.sh before a commit,
# scripts/release.sh for a package.
set -euo pipefail
cd "$(dirname "$0")/.."
TAG="${1:-[midi]}"
scripts/run-in-container.sh bash -c '
    set -euo pipefail
    scripts/container/cmake-build.sh build-linux Release ON Pamplejuce_VST3 Tests
    VERSION=$(tr -d "[:space:]" < VERSION)
    tar -C build-linux/Pamplejuce_artefacts/Release/VST3 -czf "build-linux/time-looper-${VERSION}-vst3-linux.tar.gz" "Time Looper.vst3"
    ./build-linux/Tests "$1"
' quick "$TAG"
echo "next: scripts/install.sh"
