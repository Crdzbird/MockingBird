#!/usr/bin/env bash
# Builds each benchmark app in release mode, then runs them in turn, several
# rounds, so a busy moment on the machine lands on every package and not on
# one. Results go to results/<label>.jsonl, the bundle sizes to
# results/sizes.json; summary.py prints the medians.
#   ./run.sh                          # every package
#   ./run.sh sherpa_bench vad_bench   # some of them
#   REFS="8456757 1b977d4" ./run.sh   # and this engine at older commits
#   ROUNDS=5 LIMIT=300 ./run.sh       # rounds, and seconds an app may take
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
APPS="${*:-mockingbird_bench vad_plus_bench vad_bench sherpa_bench nnnoiseless_bench baseline_bench}"
BUNDLES="$HERE/.bundles"
HISTORY="$ROOT/bench/.history"
rm -rf "$BUNDLES"
mkdir -p "$HERE/results" "$BUNDLES"

# Builds <app directory> against <repository root> and keeps only the bundle.
build() {
  local dir="$1" root="$2" label="$3"
  echo "==> building $label"
  (
    cd "$dir"
    flutter build macos --release --dart-define=MOCKINGBIRD_ROOT="$root" \
      --dart-define=AURIS_ROOT="$root" >"$BUNDLES/$label.log" 2>&1 ||
      { tail -20 "$BUNDLES/$label.log"; exit 1; }
    cp -R build/macos/Build/Products/Release/*.app "$BUNDLES/$label.app"
    flutter clean >/dev/null
  )
  rm -f "$HERE/results/$label.jsonl"
}

for app in $APPS; do build "$HERE/$app" "$ROOT" "${app%_bench}"; done

for ref in ${REFS:-}; do
  tree="$HISTORY/$ref"
  [ -d "$tree" ] || git -C "$ROOT" worktree add --detach "$tree" "$ref" >/dev/null
  app="$(find "$tree/bench/flutter_compare" -maxdepth 1 -name auris_bench -o \
    -maxdepth 1 -name mockingbird_bench | head -1)"
  if [ "$(basename "$app")" = auris_bench ]; then
    "$HERE/runtime/auris.sh" "$tree"
  elif ! grep -q arm64-only "$app/pubspec.yaml"; then
    sed -i.bak 's/^flutter:$/&\n  config:\n    enable-macos-arm64-only: true/' "$app/pubspec.yaml"
  fi
  # 0.2.3 ships .ort models and a runtime that reads nothing else, but its own
  # benchmark still named the .onnx fixtures.
  if [ -f "$tree/models/yamnet_3s.ort" ]; then
    sed -i.bak "s#paths.fixture('silero_vad.onnx')#'\${paths.root}/packages/mockingbird/assets/silero_vad.ort'#
      s#paths.fixture('yamnet_3s.onnx')#'\${paths.root}/models/yamnet_3s.ort'#" \
      "$app/lib/mockingbird_scenarios.dart"
  fi
  build "$app" "$tree" "at_$ref"
done

for round in $(seq "${ROUNDS:-3}"); do
  for bundle in "$BUNDLES"/*.app; do
    label="$(basename "$bundle" .app)"
    [ "$label" = baseline ] && continue
    echo "==> round $round: $label"
    binary="$(find "$bundle/Contents/MacOS" -type f | head -1)"
    perl -e 'alarm shift; exec @ARGV' "${LIMIT:-300}" "$binary" 2>&1 | tee -a "$BUNDLES/$label.log" |
      sed -n 's/^.*BENCH {/{/p' >>"$HERE/results/$label.jsonl" ||
      echo "$label failed, see $BUNDLES/$label.log"
  done
done

(cd "$BUNDLES" && du -sk ./*.app) | python3 -c '
import json, sys
rows = (line.split("\t") for line in sys.stdin)
print(json.dumps({p.strip()[2:-4]: int(kb) for kb, p in rows}, indent=1))
' >"$HERE/results/sizes.json"
python3 "$HERE/summary.py"
