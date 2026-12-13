#!/usr/bin/env bash
# The plugin's identity, read from CMakeLists.txt, the only place it is set. Source it:
#
#   source scripts/identity.sh
#
# Sets PRODUCT_NAME, COMPANY_NAME, BUNDLE_ID, PLUGIN_CODE, PLUGIN_MANUFACTURER_CODE, AU_TYPE
# (from AU_MAIN_TYPE), SLUG and COMPANY_SLUG (the names in lower case, spaces as hyphens, for
# file names and paths).
_cmakelists="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/CMakeLists.txt"
_identity() {
    local value
    value=$(sed -n "s/^set($1 \"\(.*\)\")$/\1/p" "$_cmakelists" | head -n 1)
    [[ -n "$value" ]] || { echo "identity.sh: no set($1 \"...\") in $_cmakelists" >&2; return 1; }
    printf '%s' "$value"
}
PRODUCT_NAME=$(_identity PRODUCT_NAME)
COMPANY_NAME=$(_identity COMPANY_NAME)
BUNDLE_ID=$(_identity BUNDLE_ID)
PLUGIN_CODE=$(_identity PLUGIN_CODE)
PLUGIN_MANUFACTURER_CODE=$(_identity PLUGIN_MANUFACTURER_CODE)
case "$(sed -n 's/^ *AU_MAIN_TYPE \([A-Za-z_]*\).*/\1/p' "$_cmakelists" | head -n 1)" in
    kAudioUnitType_MusicEffect) AU_TYPE=aumf ;;
    kAudioUnitType_Effect) AU_TYPE=aufx ;;
    kAudioUnitType_MusicDevice) AU_TYPE=aumu ;;
    *) AU_TYPE=aufx ;;
esac
SLUG=$(printf '%s' "$PRODUCT_NAME" | tr '[:upper:]' '[:lower:]' | tr ' ' '-')
COMPANY_SLUG=$(printf '%s' "$COMPANY_NAME" | tr '[:upper:]' '[:lower:]' | tr ' ' '-')
unset -f _identity
unset _cmakelists
