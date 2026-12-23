#!/usr/bin/env bash
# Build the PengVIn native Linux mod (x3gps.so) from linux/x3gps.cpp.
# Usage: scripts/pengvin/build.sh [out_dir]   (default: <repo>/dist)
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
out_dir=${1:-"$repo_root/dist"}
cxx=${CXX:-g++}
inc="$repo_root/linux/include"

if ! command -v "$cxx" >/dev/null 2>&1; then
    echo "error: C++ compiler '$cxx' not found (set CXX=...)" >&2
    exit 1
fi
if [[ ! -f "$inc/pengvin_mod.h" ]]; then
    echo "error: missing $inc/pengvin_mod.h" >&2
    exit 1
fi

version=$(sed -n 's/^version = "\([^"]*\)"/\1/p' "$repo_root/linux/mod.toml" | head -n 1)
if [[ -z "$version" ]]; then
    echo "error: no version in linux/mod.toml" >&2
    exit 1
fi

mkdir -p "$out_dir"
"$cxx" -shared -fPIC -O2 -std=c++20 -Wall -Wextra -Werror \
    -fvisibility=hidden -DX3GPS_VERSION="\"$version\"" \
    -I "$inc" \
    -o "$out_dir/x3gps.so" "$repo_root/linux/x3gps.cpp" \
    -pthread
cp "$repo_root/linux/mod.toml" "$out_dir/mod.toml"
echo "built $out_dir/x3gps.so (x3GPS $version)"
