#!/usr/bin/env bash
# The .deb (Standalone and VST3) and the VST3 tarball, in build-linux (tuning knobs on,
# the default) or build-linux-notuning (TIMELOOPER_TUNING=OFF scripts/release.sh).
set -euo pipefail
cd "$(dirname "$0")/.."
export TIMELOOPER_TUNING="${TIMELOOPER_TUNING:-ON}"
if [[ "$TIMELOOPER_TUNING" == OFF ]]; then export BUILD=build-linux-notuning; else export BUILD=build-linux; fi
scripts/run-in-container.sh ./packaging/linux/build-deb.sh
