#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$root/.build"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I"$root/firmware/AXL_Bench/src" "$root/sim/pose_preview_cli.cpp" -o "$root/.build/pose_preview_cli"
exec "$root/.build/pose_preview_cli" "$@"
