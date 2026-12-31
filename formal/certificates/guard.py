"""Produce the Q40 template embedded in the header, or verify its identity."""

import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
HEADER = ROOT.parent.parent / "include" / "peakfold.h"


def template():
    result = []
    for n in [12, 24]:
        data = json.loads((ROOT / f"bank{n}.json").read_text())
        assert data["q"] == 2**40
        for row in data["filters"]:
            result.extend(row)
    return result


def verify():
    match = re.search(r"reference\[60\]\s*=\s*\{([^}]*)\}", HEADER.read_text())
    if not match:
        raise ValueError("reference array not found")
    samples = [
        int(v.strip().removesuffix("LL")) for v in match[1].split(",") if v.strip()
    ]
    if samples != template():
        raise ValueError("header and certificate differ")
    print("60 Q40 reference coefficients match")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emit", action="store_true")
    if p.parse_args().emit:
        print(", ".join(f"{v}LL" for v in template()))
    else:
        verify()
