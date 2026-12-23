#!/usr/bin/env bash
# Assemble a ready-to-copy PengVIn mod package:
#   dist/x3gps/{mod.toml, x3gps.so, README.md, icon.png}
#
# Usage: scripts/pengvin/package.sh [out_root]   (default: <repo>/dist)
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
out_root=${1:-"$repo_root/dist"}
pkg="$out_root/x3gps"

# Start from a clean package folder so old libraries cannot linger.
rm -rf "$pkg"
mkdir -p "$pkg"
"$repo_root/scripts/pengvin/build.sh" "$pkg"
cp "$repo_root/linux/PACKAGE_README.md" "$pkg/README.md"
if [[ -f "$repo_root/linux/icon.png" ]]; then
    cp "$repo_root/linux/icon.png" "$pkg/icon.png"
elif [[ -f "$repo_root/docs/x3gps-icon.png" ]]; then
    cp "$repo_root/docs/x3gps-icon.png" "$pkg/icon.png"
fi

if [[ ! -f "$pkg/x3gps.so" || ! -f "$pkg/mod.toml" ]]; then
    echo "error: build did not produce $pkg/x3gps.so and $pkg/mod.toml" >&2
    exit 1
fi
echo "package ready: $pkg"
echo "copy that folder into PengVIn's mods folder (title.mods), enable it in the Launcher Mods tab, then launch."
