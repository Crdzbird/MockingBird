#!/usr/bin/env bash
# Lets a checkout of the old Auris build again: auris.sh <checkout>.
# It took ONNX Runtime 1.24.2 from a Swift package repository that is gone, so
# this links the same version from Microsoft's GitHub release instead.
set -euo pipefail

package="$1/packages/auris_macos/macos/auris_macos"
app="$1/bench/flutter_compare/auris_bench"
name=onnxruntime-osx-arm64-1.24.2
sha=0af4fa503e8ea285245b47ee42d0a7461b8156a81270857da0c1d4ecf858abde
[ -d "$package/onnxruntime.xcframework" ] && exit 0

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
curl -fsSL -o "$work/ort.tgz" \
  "https://github.com/microsoft/onnxruntime/releases/download/v1.24.2/$name.tgz"
echo "$sha  $work/ort.tgz" | shasum -a 256 -c - >/dev/null
tar -xzf "$work/ort.tgz" -C "$work"
xcodebuild -create-xcframework \
  -library "$work/$name/lib/libonnxruntime.1.24.2.dylib" \
  -headers "$work/$name/include" \
  -output "$package/onnxruntime.xcframework" >/dev/null

python3 - "$package/Package.swift" "$app/pubspec.yaml" <<'PY'
import pathlib
import re
import sys

manifest, pubspec = map(pathlib.Path, sys.argv[1:])
text = manifest.read_text()
text = re.sub(r"\.package\(url: [^)]*\),", "", text)
text = re.sub(r"\.product\(name: \"onnxruntime\"[^)]*\)", '"onnxruntime"', text)
target = '.binaryTarget(name: "onnxruntime", path: "onnxruntime.xcframework"),'
text = text.replace("    targets: [\n", f"    targets: [\n        {target}\n", 1)
manifest.write_text(text)
flags = "  config:\n    enable-macos-arm64-only: true\n"
pubspec.write_text(pubspec.read_text().replace("\nflutter:\n", "\nflutter:\n" + flags, 1))
PY
