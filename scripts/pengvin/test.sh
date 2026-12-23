#!/usr/bin/env bash
# Build the PengVIn x3gps mod with its unit tests and run them.
# Needs only g++ (C++20); no game files are used.
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cxx=${CXX:-g++}
out=$(mktemp -d "${TMPDIR:-/tmp}/x3gps-test.XXXXXX")
trap 'rm -rf "$out"' EXIT

"$cxx" -O1 -g -std=c++20 -Wall -Wextra -Wno-unused-parameter -Werror \
    -I "$repo_root/linux/include" \
    -o "$out/test_x3gps" \
    "$repo_root/linux/tests/test_x3gps.cpp" -pthread
"$out/test_x3gps"
