#!/usr/bin/env python3
"""Writes or checks the version everywhere it is repeated.

    scripts/set_version.py 0.3.0     write it
    scripts/set_version.py --check   fail if a file or a changelog disagrees

include/mockingbird/mockingbird.h holds the version; CMake and the engine read
it from there. Package managers need it in their own files, which this keeps in
step. After writing, rebuild the web modules and run scripts/sync_native.sh.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "include/mockingbird/mockingbird.h"
BINDINGS = ROOT / "packages/mockingbird_platform_interface/lib/src/bindings.dart"
PARTS = ("MAJOR", "MINOR", "PATCH")
SEMVER = r"\d+\.\d+\.\d+"


def targets() -> list[tuple[Path, str]]:
    """Each file with a pattern whose group 2 is a version."""
    packages = sorted((ROOT / "packages").glob("mockingbird*/pubspec.yaml"))
    example = ROOT / "packages/mockingbird/example/pubspec.yaml"
    out = [(p, rf"(?m)^(version: )({SEMVER})$") for p in packages]
    out += [(p, rf"(?m)^(  mockingbird\w*: \^)({SEMVER})$") for p in [*packages, example]]
    for name in ("ios", "macos"):
        spec = ROOT / f"packages/mockingbird_{name}/{name}/mockingbird_{name}.podspec"
        out.append((spec, rf"(s\.version\s*= ')({SEMVER})"))
    out.append((ROOT / "bindings/python/pyproject.toml", rf'(?m)(^version = ")({SEMVER})'))
    out.append((ROOT / "bindings/python/mockingbird/__init__.py", rf'(__version__ = ")({SEMVER})'))
    return out


def header_version() -> str:
    text = HEADER.read_text()
    return ".".join(re.search(rf"MOCKINGBIRD_VERSION_{p} (\d+)", text)[1] for p in PARTS)


def write_parts(path: Path, version: str, pattern: str) -> None:
    text = path.read_text()
    for part, value in zip(PARTS, version.split(".")):
        text = re.sub(pattern.format(part), rf"\g<1>{value}", text)
    path.write_text(text)


def write(version: str) -> None:
    write_parts(HEADER, version, r"(#define MOCKINGBIRD_VERSION_{} )\d+")
    write_parts(BINDINGS, version, r"(const int MOCKINGBIRD_VERSION_{} = )\d+")
    for path, pattern in targets():
        path.write_text(re.sub(pattern, rf"\g<1>{version}", path.read_text()))


def problems(version: str) -> list[str]:
    found = []
    for path, pattern in targets():
        for match in re.finditer(pattern, path.read_text()):
            if match[2] != version:
                found.append(f"{path.relative_to(ROOT)}: {match[2]}")
    generated = re.findall(r"const int MOCKINGBIRD_VERSION_\w+ = (\d+)", BINDINGS.read_text())
    if ".".join(generated) != version:
        found.append(f"{BINDINGS.relative_to(ROOT)}: {'.'.join(generated)}")
    for log in sorted((ROOT / "packages").glob("mockingbird*/CHANGELOG.md")):
        if not log.read_text().startswith(f"## {version}\n"):
            found.append(f"{log.relative_to(ROOT)}: no section for {version} at the top")
    return found


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    if sys.argv[1] != "--check":
        if not re.fullmatch(SEMVER, sys.argv[1]):
            print(f"not a version: {sys.argv[1]}")
            return 2
        write(sys.argv[1])
    found = problems(header_version())
    print("\n".join(found) or f"version {header_version()} everywhere")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
