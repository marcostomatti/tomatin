#!/usr/bin/env bash
# Builds the host tests with coverage, runs them, and prints line coverage.
# Run from the repository root.
set -euo pipefail
C=build/host-cov
find "$C" -name '*.profraw' -delete 2>/dev/null || true
cmake -S firmware/test_host -B "$C" -DTC_COVERAGE=ON >/dev/null
cmake --build "$C" >/dev/null
LLVM_PROFILE_FILE="$PWD/$C/%p.profraw" ctest --test-dir "$C" --output-on-failure
xcrun llvm-profdata merge -o "$C/all.profdata" "$C"/*.profraw
bins=("$C"/test_*)
args=("${bins[0]}")
for b in "${bins[@]:1}"; do args+=("-object=$b"); done
xcrun llvm-cov report "${args[@]}" -instr-profile="$C/all.profdata" \
  firmware/components/core firmware/components/config firmware/components/assets \
  firmware/components/config_store firmware/main/engine_values.c
