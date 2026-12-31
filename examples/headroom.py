"""Pass one 64-frame test pattern to the raw PCM reader."""

import json
from pathlib import Path
import struct
import subprocess
import sys

meter = Path(sys.argv[1]).resolve(strict=True)
rate = sys.argv[2] if len(sys.argv) == 3 else "48000"
samples = struct.pack("<4f", 0.5, 0.5, -0.5, -0.5) * 16
result = subprocess.run([str(meter), "--raw", rate, "1"], input=samples,
                        stdout=subprocess.PIPE, check=True)
row = json.loads(result.stdout)
print(f'{row["frames"]} frames, {row["factor"]}x, peak {row["peak"]:.6f}, '
      f'{row["dbtp"]:.5f} dBTP')
