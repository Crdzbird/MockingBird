#!/usr/bin/env bash
# Builds an untouched `flutter create` app that uses the packages of this
# checkout, as a person who just added mockingbird would. The example cannot
# show what such an app runs into, because it sets its own SDK versions.
#   scripts/build_new_app.sh <empty or missing directory> apk --release
set -euo pipefail

if [ $# -lt 2 ] || [ -n "$(ls -A "$1" 2>/dev/null)" ]; then
  echo "usage: build_new_app.sh <empty or missing directory> <flutter build arguments>" >&2
  exit 2
fi

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APP="$1"
shift

flutter create --project-name new_app "$APP" >/dev/null
cd "$APP"
{
  echo "dependency_overrides:"
  for package in "$ROOT"/packages/mockingbird*; do
    printf '  %s:\n    path: %s\n' "$(basename "$package")" "$package"
  done
} > pubspec_overrides.yaml
flutter pub add mockingbird
flutter build "$@"
