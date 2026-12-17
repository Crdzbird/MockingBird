"""Prints the medians of the runs bench/history.sh collected as two Markdown
tables, one column per commit: CPU share, then packet latency at p50 and p99
and the delay before speech is reported."""

import re
import statistics
import sys
from collections import defaultdict
from pathlib import Path

CPU = re.compile(r"^(.{28,30}?)\s+RTF [\d.]+\s+\(\s*([\d.]+)% of a core\)")
LATENCY = re.compile(
    r"^(.{30})\s+p50\s+([\d.]+).*p99\s+([\d.]+).*speech after\s+(-?[\d.]+)"
)


def medians(path, pattern):
    runs = defaultdict(list)
    for line in path.read_text().splitlines():
        if found := pattern.match(line):
            name, *values = found.groups()
            runs[name.strip()].append([float(v) for v in values])
    return {
        name: [statistics.median(column) for column in zip(*values)]
        for name, values in runs.items()
    }


def table(results, refs, suffix, pattern, show):
    found = {ref: medians(results / f"{ref}.{suffix}", pattern) for ref in refs}
    print("| | " + " | ".join(refs) + " |")
    print("|---" * (len(refs) + 1) + "|")
    for name in found[refs[-1]]:
        cells = (show(found[ref][name]) if name in found[ref] else "" for ref in refs)
        print(f"| {name} | " + " | ".join(cells) + " |")


def main():
    results, refs = Path(sys.argv[1]), sys.argv[2:]
    print("\nShare of one core\n")
    table(results, refs, "cpu", CPU, lambda v: f"{v[0]:.2f}%")
    print("\nPacket latency p50, p99; speech reported after (ms)\n")
    table(results, refs, "latency", LATENCY, lambda v: f"{v[0]:.1f}, {v[1]:.1f}; {v[2]:.0f}")


if __name__ == "__main__":
    main()
