"""Prints the medians of results/*.jsonl as a Markdown table, one row per
package and scenario, and each app's size over the empty Flutter app. Stops if
a run detected nothing: its model did not load, and it timed an idle engine."""

import json
import statistics
from collections import defaultdict
from pathlib import Path

RESULTS = Path(__file__).parent / "results"
SPEECH = ("speech_begin", "speech_start", "speech_seconds")
PROOF = {
    "vad_neural": SPEECH,
    "sound_class": ("sound_class_events",),
    "sound_class_fp32": ("inferences",),
    "sound_class_int8": ("inferences",),
    "everything": ("sound_class_events",),
    "everything_no_gate": ("sound_class_events",),
}


def check(label, run):
    scenario, counters = run["scenario"], run["counters"]
    names = PROOF.get(scenario, ())
    if names and not any(counters.get(name) for name in names):
        raise SystemExit(f"{label}: {scenario} detected nothing: {counters}")


def rows():
    for path in sorted(RESULTS.glob("*.jsonl")):
        runs = defaultdict(list)
        for line in path.read_text().splitlines():
            run = json.loads(line)
            check(path.stem, run)
            runs[run["scenario"]].append(run)
        for scenario, found in runs.items():
            yield scenario, path.stem, found


def main():
    print("| Scenario | App | Share of one core | Range | Peak RSS | Runs |")
    print("|---|---|---|---|---|---|")
    for scenario, label, found in sorted(rows(), key=lambda r: (r[0], r[1])):
        cpu = [100 * run["cpu_share"] for run in found]
        rss = statistics.median(run["rss_peak_mb"] for run in found)
        print(
            f"| {scenario} | {label} | {statistics.median(cpu):.2f}% "
            f"| {min(cpu):.2f} to {max(cpu):.2f}% | {rss:.0f} MB | {len(found)} |"
        )
    sizes = RESULTS / "sizes.json"
    if not sizes.exists():
        return
    kb = json.loads(sizes.read_text())
    empty = kb.pop("baseline", 0)
    print("\n| App | Bundle over an empty app |\n|---|---|")
    for label, size in sorted(kb.items(), key=lambda item: item[1]):
        print(f"| {label} | {(size - empty) / 1024:.1f} MB |")


if __name__ == "__main__":
    main()
