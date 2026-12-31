"""Check the trial structure and summarize saved or freshly measured timings."""

import csv
import math
import sys
from itertools import product
from statistics import median
from pathlib import Path


def require(ok, item):
    if not ok:
        raise ValueError(item)


def summarize(path):
    with path.open(newline="") as f:
        rows = list(csv.DictReader(f))
    require(len(rows) == 80, "expected 80 paired trials")
    fields = ("meter_ns", "full_ns", "cli_ns", "full_cli_ns")
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(("case", "rate", "skipped", "meter_ms", "full_ms",
                  "cli_ms", "full_cli_ms", "meter_wins", "cli_wins"))
    for name, rate in product(("noise", "quiet-tail", "plateau", "silence"),
                              ("48000", "96000")):
        group = [r for r in rows if (r["case"], r["rate"]) == (name, rate)]
        require(sorted(int(r["trial"]) for r in group) == list(range(10)), name)
        same = {(float(r["left"]), float(r["right"]), int(r["envelope"]),
                 int(r["chord"])) for r in group}
        require(len(same) == 1, name)
        a, b, envelope, chord = same.pop()
        require(all(math.isfinite(x) and x >= 0 for x in (a, b)), name)
        require(envelope >= 0 and chord >= 0 and envelope + chord <= 524288, name)
        times = [[int(r[key]) for r in group] for key in fields]
        require(all(v > 0 for series in times for v in series), name)
        ms = [f"{median(series)/1e6:.4f}" for series in times]
        wins = [sum(x < y for x, y in zip(times[j], times[j+1])) for j in (0, 2)]
        out.writerow((name, rate, envelope + chord, *ms, *wins))


if __name__ == "__main__":
    summarize(Path(sys.argv[1]))
