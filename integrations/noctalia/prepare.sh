#!/usr/bin/env bash
# Stage a reviewable source-only plugin for noctalia-dev/community-plugins.
set -euo pipefail
cd "$(dirname "$0")/../.."
cover=${1:-out/community/thumbnail.webp}
test -s "$cover" || { echo "Pass the 960x540 WebP from Noctalia's thumbnail generator." >&2; exit 1; }
mkdir -p build
root=$(mktemp -d "$PWD/build/community.XXXXXX")
dest=$root/asciispace
mkdir -p "$dest/translations"
cp plugin/*.luau plugin/browse.mjs LICENSE integrations/noctalia/README.md "$dest/"
cp "$cover" "$dest/thumbnail.webp"
cp plugin/translations/en.json "$dest/translations/"
# No bundled executable or direct Wayland output in the catalog.
sed -e 's/"sleep"/"asciispace-render"/' \
    -e '/^\[\[setting\]\]/,/^\[\[layer\]\]/{ /^\[\[layer\]\]/!d; }' plugin/plugin.toml > "$dest/plugin.toml"
sed -i 's/^local native = .*/local native = true/' "$dest/service.luau"
noctalia plugins lint "$dest" >&2
echo "$root"
