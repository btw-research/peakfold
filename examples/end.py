"""Compare one stream with the same samples followed by explicit padding."""

import json
import struct
import subprocess
import sys
from pathlib import Path

meter = Path(sys.argv[1]).resolve(strict=True)
for rate in (48000, 96000, 192000):
    for padding in (0, 24):
        data = bytes(38 * 4) + struct.pack("<ff", 0.5, 0.5) + bytes(padding * 4)
        out = subprocess.run([str(meter), "--raw", str(rate), "1"], input=data,
                             stdout=subprocess.PIPE, check=True)
        report = json.loads(out.stdout)
        print(rate, report["frames"], report["factor"], f'{report["peak"]:.6f}')
