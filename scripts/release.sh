#!/usr/bin/env bash
# The .deb (Standalone and VST3) and the VST3 tarball, with link-time optimisation, in its
# own folder, build-linux-release.
set -euo pipefail
cd "$(dirname "$0")/.."
export PLUGIN_LTO=ON
export BUILD=build-linux-release
scripts/run-in-container.sh ./packaging/linux/build-deb.sh
