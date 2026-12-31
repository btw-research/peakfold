"""Run the full and screened meters on identical synthetic stereo buffers."""

import argparse
from array import array
import csv
import json
from pathlib import Path
import subprocess
import sys
from time import perf_counter_ns


def inputs():
    # Exact dyadic samples. Cover easy and unfavorable conditions.
    frames = 262144
    noise = array("f")
    seed = 71239
    for _ in range(2 * frames):
        seed = (1664525 * seed + 1013904223) % (2**32)
        noise.append(((seed >> 16) - 32768) / 32768)
    yield "noise", noise.tobytes()
    tail = array("f", (x / 32 for x in noise))
    tail[:4] = array("f", [1, -1, 1, -1])
    yield "quiet-tail", tail.tobytes()
    steps = array("f", [0.75, -0.75]) * frames
    steps[:4] = array("f", [1, -1, 1, -1])
    yield "plateau", steps.tobytes()
    yield "silence", bytes(2 * frames * 4)


def scan(exe, rate, data):
    start = perf_counter_ns()
    output = subprocess.run([exe, "--raw", rate, "2"], input=data,
                            stdout=subprocess.PIPE, check=True).stdout
    return output, perf_counter_ns() - start


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("meter", "full", "detector"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    if sys.byteorder != "little" or array("f").itemsize != 4:
        raise SystemExit("Expected little-endian binary32.")
    normal, full, detector = (str(x.resolve(strict=True))
                              for x in (args.meter, args.full, args.detector))
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(("case", "rate", "trial", "left", "right", "envelope", "chord",
                  "meter_ns", "full_ns", "cli_ns", "full_cli_ns"))
    for name, data in inputs():
        for rate in ("48000", "96000"):
            expected = scan(full, rate, data)[0]
            if scan(normal, rate, data)[0] != expected:
                raise ValueError("CLI reports disagree")
            report = json.loads(expected)
            result = subprocess.run([detector, rate], input=data,
                                    stdout=subprocess.PIPE, check=True)
            rows = list(csv.reader(result.stdout.decode().splitlines()))
            if len(rows) != 10:
                raise ValueError("missing detector trial")
            for rep, row in enumerate(rows):
                index, fast, slow, left, right, amplitude, slope = row
                if int(index) != rep or [float(left), float(right)] != report["peaks"]:
                    raise ValueError("detector and CLI disagree")
                times = [0, 0]
                for j in range(2):
                    which = (rep + j) % 2
                    actual, times[which] = scan((normal, full)[which], rate, data)
                    if actual != expected or times[which] <= 0:
                        raise ValueError("invalid timed result")
                out.writerow((name, rate, rep, left, right, amplitude, slope,
                              fast, slow, *times))


if __name__ == "__main__":
    main()
