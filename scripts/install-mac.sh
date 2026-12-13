#!/usr/bin/env bash
# Installs a release of the plugin on this Mac: downloads the macOS zip from GitHub Releases,
# copies the AU and the VST3 into ~/Library/Audio/Plug-Ins, and checks the AU with auval.
# The product name, AU type and codes come from CMakeLists.txt (scripts/identity.sh).
#
#   scripts/install-mac.sh [version]      (default: the VERSION file)
#
# The build is unsigned. curl does not mark its downloads as quarantined, so macOS lets the
# plug-ins load; the quarantine flag is cleared anyway, in case the files came another way.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/identity.sh

# The GitHub repo that publishes this plugin's releases, as owner/name. This starter has no
# releases: set it when the plugin has its own repo.
RELEASE_REPO="OWNER/REPO"
[[ "$RELEASE_REPO" != "OWNER/REPO" ]] || { echo "Set RELEASE_REPO in scripts/install-mac.sh to the repo that publishes releases" >&2; exit 1; }

VERSION="${1:-$(tr -d '[:space:]' < VERSION)}"
# GitHub Releases turns the spaces in an asset's name into dots.
ZIP="${PRODUCT_NAME// /.}-${VERSION}-macOS.zip"
URL="https://github.com/${RELEASE_REPO}/releases/download/v${VERSION}/${ZIP}"
DEST="$HOME/Library/Audio/Plug-Ins"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

echo "Downloading $URL"
curl -fL --progress-bar -o "$TMP/release.zip" "$URL"
unzip -q "$TMP/release.zip" -d "$TMP/release"

AU=$(find "$TMP/release" -type d -name "$PRODUCT_NAME.component" -print -quit)
VST3=$(find "$TMP/release" -type d -name "$PRODUCT_NAME.vst3" -print -quit)
[[ -n "$AU" && -n "$VST3" ]] || { echo "The zip has no $PRODUCT_NAME.component or $PRODUCT_NAME.vst3" >&2; exit 1; }

mkdir -p "$DEST/Components" "$DEST/VST3"
rm -rf "$DEST/Components/$PRODUCT_NAME.component" "$DEST/VST3/$PRODUCT_NAME.vst3"
ditto "$AU" "$DEST/Components/$PRODUCT_NAME.component"
ditto "$VST3" "$DEST/VST3/$PRODUCT_NAME.vst3"
xattr -dr com.apple.quarantine "$DEST/Components/$PRODUCT_NAME.component" "$DEST/VST3/$PRODUCT_NAME.vst3" 2>/dev/null || true
echo "Installed in $DEST/Components and $DEST/VST3"

# Make macOS rescan Audio Units, then validate.
killall -9 AudioComponentRegistrar 2>/dev/null || true
auval -v "$AU_TYPE" "$PLUGIN_CODE" "$PLUGIN_MANUFACTURER_CODE"
