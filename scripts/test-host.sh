#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "${repo_root}/.build"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I"${repo_root}/sim/include" "${repo_root}/sim/tests/motion_gate_test.cpp" \
  -o "${repo_root}/.build/motion_gate_test"
"${repo_root}/.build/motion_gate_test"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I"${repo_root}/firmware/AXL_Bench/src" "${repo_root}/firmware/tests/bench_core_test.cpp" \
  -o "${repo_root}/.build/bench_core_test"
"${repo_root}/.build/bench_core_test"
