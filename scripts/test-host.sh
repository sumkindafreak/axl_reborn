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
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I"${repo_root}/firmware/AXL_Bench/src" "${repo_root}/sim/tests/pose_preview_test.cpp" \
  -o "${repo_root}/.build/pose_preview_test"
"${repo_root}/.build/pose_preview_test"
trace="$(bash "${repo_root}/scripts/preview-axl.sh" CURIOUS 1000 2)"
grep -Fxq "SIM_ONLY,200,1,0,140,0,0,0,0,32" <<<"$trace"
grep -Fxq "SIM_ONLY,400,0,0,0,0,0,0,0,0" <<<"$trace"
if "${repo_root}/.build/pose_preview_cli" NOD 1000 2 >/dev/null 2>&1; then
  echo "FAIL: disabled nod capability accepted" >&2
  exit 1
fi
calibrated="$("${repo_root}/.build/pose_preview_cli" SPEAKING 500 4 100 900)"
grep -Fxq "SIM_ONLY,0,1,0,0,500,0,0,0,0" <<<"$calibrated"
grep -Fxq "SIM_ONLY,500,0,0,0,100,0,0,0,0" <<<"$calibrated"
if "${repo_root}/.build/pose_preview_cli" SPEAKING 500 4 900 100 >/dev/null 2>&1; then
  echo "FAIL: reversed simulated jaw endpoints accepted" >&2
  exit 1
fi
echo "PASS: 6 end-to-end CLI checks"
# Keep the standalone Arduino sketch self-contained without silently forking
# the original preview implementation.
cmp "${repo_root}/firmware/AXL_Bench/src/PosePreview.hpp" "${repo_root}/firmware/AXL_P4_Sim/src/PosePreview.hpp"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I"${repo_root}/firmware/AXL_P4_Sim/src" "${repo_root}/sim/tests/motion_scheduler_test.cpp" \
  -o "${repo_root}/.build/motion_scheduler_test"
"${repo_root}/.build/motion_scheduler_test"
