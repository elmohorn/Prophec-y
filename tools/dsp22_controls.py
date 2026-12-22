"""Scan both banks. Compare slow internal clocks with the 120 BPM reference."""
import csv
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np

renderer = Path(sys.argv[1]).resolve()
assets = Path("plugin/assets/presets")
out = Path(sys.argv[2])
out.mkdir(exist_ok=True, parents=True)


def read(msg, pos):
    group, bit = divmod(pos, 7)
    h = 6+8*group
    return msg[h+1+bit] + 128*((msg[h] >> bit) & 1)


with tempfile.TemporaryDirectory() as tmp, (out/"controls.csv").open("w") as f:
    root = Path(tmp)
    (root/assets).mkdir(parents=True)
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["patch", "bpm", "rate", "amp", "first100_ms", "rms_dbfs"])
    for bank in ("factory", "omom"):
        file = assets/f"sequential_{bank}.syx"
        (root/file).write_bytes(file.read_bytes())
    for bank in ("factory", "omom"):
        file = assets/f"sequential_{bank}.syx"
        raw = file.read_bytes()
        for start in range(0, len(raw), 1178):
            msg = raw[start:start+1178]
            if not read(msg, 61) or read(msg, 87) > 60:
                continue
            key = f"{bank}_{msg[4]*100+msg[5]}"
            for bpm in (read(msg, 87), 120):
                changed = bytearray(raw)
                changed[start+7+87+87//7] = bpm  # both BPM values fit in 7 bits
                (root/file).write_bytes(changed)
                subprocess.run([renderer, tmp, "0", key, "2"], cwd=root, check=True,
                               stdout=subprocess.DEVNULL)
                wave = root/f"{key}_1.raw"
                x = np.fromfile(wave, np.float32).reshape(144000, 2)
                wave.unlink()
                assert np.isfinite(x).all()
                hits = np.flatnonzero(np.max(np.abs(x), axis=1)>1e-5)
                writer.writerow([key, bpm, read(msg, 59), read(msg, 69),
                                 round(hits[0]/48, 2) if hits.size else "",
                                 round(10*np.log10(np.mean(x*x)), 3)])
        (root/file).write_bytes(raw)
