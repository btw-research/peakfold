"""Smoke and malformed-input checks plus three intersample-peak examples."""

import json
import math
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

exe = str(Path(sys.argv[1]).resolve())


def call(args, data=None, ok=True):
    p = subprocess.run(
        [exe, *map(str, args)], input=data, capture_output=True, check=False
    )
    if not ok:
        if p.returncode != 2 or p.stdout:
            raise RuntimeError(p)
        return None
    if p.returncode or p.stderr:
        raise RuntimeError(p)
    return json.loads(p.stdout)


def raw(rate, channels, values):
    return call(["--raw", rate, channels], struct.pack(f"<{len(values)}f", *values))


for rate in [48000, 96000, 192000]:
    z = raw(rate, 2, [0.0] * 100)
    assert z["frames"] == 50 and z["peak"] == 0 and z["dbtp"] is None
    x = raw(rate, 2, [1.0, 0.5] * 2)
    assert x["peaks"] == [1.0, 0.5] and x["dbtp"] == 0

for bad in [
    b"",
    b"abcdefg",
    struct.pack("<f", 0.3),
    struct.pack("<ff", float("nan"), 0.3),
    struct.pack("<ff", float("inf"), 0.3),
    struct.pack("<ff", 0.9, 17.0),
]:
    call(["--raw", 48000, 2], bad, False)
for arg in [[0, 1], [44100, 0], [-1, 1], [192000, 257], ["abc", 1]]:
    call(["--raw", *arg], b"12345678", False)
for token in ["", " 1", "\t1", "1 ", "+1", " -18446744073709551615", "1x"]:
    call(["--raw", token, 1], b"\0" * 4, False)
    call(["--raw", 48000, token], b"\0" * 4, False)

for rate in [48000, 96000, 192000]:

    def sample(j, rate=rate):
        gain = min(j / rate * 100, (2 * rate - 1 - j) / rate * 100, 1)
        return gain * math.sin(j * math.pi / 2 + math.pi / 4) * 10 ** (-6 / 20)

    samples = [sample(j) for j in range(2 * rate)]
    r = raw(rate, 1, samples)
    target = -6 if rate < 192000 else -6 - 10 * math.log10(2)
    assert abs(r["dbtp"] - target) < 0.05, r
    print(rate, r)

if "path.wav" in subprocess.check_output([exe, "--help"], text=True):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "test.wav"
        with wave.open(str(path), "wb") as f:
            f.setparams((1, 2, 48000, 0, "NONE", ""))
            f.writeframes(struct.pack("<hh", 13500, -17600) * 20000)
        assert call([path]) == raw(48000, 1, [13500 / 32768, -17600 / 32768] * 20000)
