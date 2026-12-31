"""Compare complete CLI reports on synthetic inputs against direct convolution."""

import argparse
import csv
import json
import math
import struct
import subprocess
import sys
from pathlib import Path


def single(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def oracle(channel, factor):
    peak = max(map(abs, channel))
    if factor == 1:
        return peak
    for k in range(1, factor):
        taps = []
        for j in range(k, 48, factor):
            t = (j - 24) * math.pi / factor
            window = (1 - math.cos((2 * math.pi * j) / 48)) / 2
            taps.append(math.sin(t) / t * window)
        for i in range(len(channel)):
            acc = 0.0
            for lag in range(min(i + 1, len(taps))):
                acc += channel[i - lag] * taps[lag]
            peak = max(peak, abs(single(acc)))
    return peak


def cases():
    # A constant run, a step at the end and the same step with explicit zeros.
    yield "constant", ([0.5] * 40,)
    yield "end", ([0.0] * 38 + [0.5, 0.5],)
    yield "padded", ([0.0] * 38 + [0.5, 0.5] + [0.0] * 24,)
    yield "silence", ([0.0] * 65, [0.0] * 65)
    # Overlap the command's 16,384-frame read boundary on different channels.
    for n in (63, 64, 65, 1023, 1024, 1025, 16383, 16384, 16385, 16416):
        a = [0.0] * n
        b = [0.0] * n
        a[min(16383, n-2)] = a[min(16384, n-1)] = 0.875
        b[2:6] = [0.625, 0.625, -0.625, -0.625]
        yield "two-steps", (a, b)


def run(binary):
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(("case", "frames", "channels", "rate", "factor", "sample",
                  "first", "second", "peak", "dbtp"))
    for name, channels in cases():
        n = len(channels[0])
        values = [v for frame in zip(*channels, strict=True) for v in frame]
        data = struct.pack(f"<{len(values)}f", *values)
        sample = max(map(abs, values))
        for rate, factor in ((48000, 4), (95999, 4), (96000, 2),
                             (191999, 2), (192000, 1)):
            response = subprocess.run(
                [str(binary), "--raw", str(rate), str(len(channels))],
                input=data, stdout=subprocess.PIPE, check=True)
            got = json.loads(response.stdout)
            peaks = [oracle(c, factor) for c in channels]
            peak = max(peaks)
            if (got["frames"], got["channels"], got["rate"], got["factor"],
                    got["peaks"], got["peak"]) != (n, len(channels), rate,
                                                   factor, peaks, peak):
                raise ValueError((name, n, rate, peaks, got))
            db = got["dbtp"]
            if (peak == 0 and db is not None) or (peak and not math.isclose(
                    db, 20 * math.log10(peak), abs_tol=1e-9, rel_tol=0)):
                raise ValueError((name, n, rate, peak, db))
            out.writerow((name, n, len(channels), rate, factor, sample,
                          peaks[0], peaks[1] if len(peaks) > 1 else "", peak, db))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    run(parser.parse_args().executable.resolve(strict=True))
