#!/usr/bin/env bash
# This engine against its own past: builds older commits, Auris included, next
# to the working tree and runs the same CPU and latency benchmarks on each, in
# turn, several rounds. Every build links the same ONNX Runtime, and each
# commit uses the models it shipped. Older engines only take pushed audio, and
# there the two paths were the same.
#   bench/history.sh                     # 0.2.3 and the last Auris commit
#   bench/history.sh <commit> [<commit>]
#   ROUNDS=5 SECONDS_PER_CASE=30 bench/history.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$ROOT/bench/.history"
ROUNDS="${ROUNDS:-3}"
SECONDS_PER_CASE="${SECONDS_PER_CASE:-20}"
REFS="${*:-8456757 1b977d4}"
mkdir -p "$WORK/stub" "$WORK/results"
rm -f "$WORK/results/"*

cat >"$WORK/stub/live_feed.hpp" <<'CPP'
#pragma once
#include <cstdint>
namespace bench {
struct LiveFeed {
    static void install() {}
    static void deliver(const int16_t*, uint32_t, uint64_t) {}
};
}
CPP

# The latency benchmark with the names the commit used, against its library.
build_old() {
  local ref="$1" tree="$WORK/$1" name upper
  [ -d "$tree" ] || git -C "$ROOT" worktree add --detach "$tree" "$ref" >/dev/null
  name=mockingbird
  [ -d "$tree/include/auris" ] && name=auris
  upper="$(tr '[:lower:]' '[:upper:]' <<<"$name")"
  cmake -S "$tree" -B "$tree/out" -DCMAKE_BUILD_TYPE=Release \
    "-D${upper}_ENABLE_TESTS=ON" "-D${upper}_ENABLE_NEURAL_VAD=ON" \
    "-D${upper}_BUILD_SHARED=ON" >/dev/null 2>&1
  cmake --build "$tree/out" -j 8 >/dev/null 2>&1
  sed "s/mockingbird/$name/g; s/MOCKINGBIRD/$upper/g" "$ROOT/bench/latency.cpp" >"$tree/out/latency.cpp"
  c++ -std=c++20 -O2 -I "$WORK/stub" -I "$ROOT/bench" -I "$tree/include" \
    "-D${upper}_BENCH_FIXTURE_DIR=\"$tree/tests/fixtures\"" "$tree/out/latency.cpp" \
    -L "$tree/out" "-l$name" "-Wl,-rpath,$tree/out" -o "$tree/out/bench_latency"
  ln -sf "bench_$name" "$tree/out/bench_cpu"
}

echo "==> building the working tree"
cmake -S "$ROOT" -B "$WORK/now" -DCMAKE_BUILD_TYPE=Release -DMOCKINGBIRD_ENABLE_TESTS=ON \
  -DMOCKINGBIRD_ENABLE_NEURAL_VAD=ON >/dev/null 2>&1
cmake --build "$WORK/now" -j 8 --target bench_mockingbird bench_latency >/dev/null 2>&1
for ref in $REFS; do
  echo "==> building $ref"
  build_old "$ref"
done

for round in $(seq "$ROUNDS"); do
  echo "==> round $round"
  "$WORK/now/bench_mockingbird" "$SECONDS_PER_CASE" >>"$WORK/results/now.cpu"
  "$WORK/now/bench_latency" "$SECONDS_PER_CASE" >>"$WORK/results/now.latency"
  for ref in $REFS; do
    "$WORK/$ref/out/bench_cpu" "$SECONDS_PER_CASE" >>"$WORK/results/$ref.cpu"
    "$WORK/$ref/out/bench_latency" "$SECONDS_PER_CASE" pushed >>"$WORK/results/$ref.latency"
  done
done
python3 "$ROOT/bench/history.py" "$WORK/results" $REFS now
