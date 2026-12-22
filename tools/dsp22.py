"""Measure 025 using the unmodified DSP-20 renderer and disposable banks."""
import csv
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

import numpy as np

renderer = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2])
out.mkdir(exist_ok=True, parents=True)
assets = Path("plugin/assets/presets")
bank = (assets / "sequential_factory.syx").read_bytes()
start = 25 * 1178
source = bank[start:start+1178]
assert source[:6] == bytes.fromhex("f0 01 2d 02 00 19") and source[-1] == 247


def edit(changes):
    msg = bytearray(source)
    for index, value in changes.items():
        group, bit = divmod(index, 7)
        header = 6 + 8 * group
        msg[header] = (msg[header] & ~(1 << bit)) | ((value >> 7) << bit)
        msg[header+1+bit] = value & 127
    return msg


def measure(x):
    peaks = np.max(np.abs(x), axis=1)
    def onset(db):
        hits = np.flatnonzero(peaks > 10 ** (db/20))
        return round(hits[0]/48, 2) if hits.size else ""
    return [onset(-100), onset(-60), round(10*math.log10(np.mean(x*x)), 3),
            round(20*math.log10(peaks.max()), 3)]


variants = {"original": {}, "no_amp": {69: 0}, "no_lp": {67: 0},
            "no_pitch": {64: 0}, "no_pwm": {66: 0}, "120bpm": {87: 120},
            "rate63": {59: 63}, "rate64": {59: 64}, "rate65": {59: 65}}
audio = {}
with tempfile.TemporaryDirectory() as tmp, (out/"attack.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["variant", "gesture", "wheel", "onset100_ms", "onset60_ms", "rms_dbfs", "peak_dbfs"])
    root = Path(tmp)
    (root/assets).mkdir(parents=True)
    omom = assets/"sequential_omom.syx"
    (root/omom).symlink_to(omom.resolve())
    for name, changes in variants.items():
        (root/assets/"sequential_factory.syx").write_bytes(bank[:start]+edit(changes)+bank[start+1178:])
        for mode in ["short", "held"]:
            subprocess.run([renderer, tmp, "0", "factory_25", "2", mode],
                           cwd=root, check=True, stdout=subprocess.DEVNULL)
            for g in [0, 1]:
                data = np.fromfile(root/f"factory_25_{g}.raw", np.float32).reshape(-1, 2)
                assert len(data) == (576000 if mode == "held" else 144000)
                assert np.isfinite(data).all()
                writer.writerow([name, mode, 127*g, *measure(data)])
                if g and name in ("original", "rate64"):
                    audio[name, mode] = data

# Export a volatile edit buffer, without a bank or destination slot.
label = b"Still Hope 30 BPM".ljust(20)
patch = edit({59: 64, **dict(enumerate(label, 107))})
(out/"Prophec-Y-DSP22-Hope.syx").write_bytes(b"\xf0\x01\x2d\x03"+patch[6:])
clips = []
for mode in ("short", "held"):
    for name in ("original", "rate64"):
        x = audio[name, mode].copy()
        x[-480:] *= np.linspace(1, 0, 480)[:, None]
        clips.extend([x, np.zeros((24000, 2))])
ab = np.concatenate(clips)
with wave.open(str(out/"Prophec-Y-DSP22-AB.wav"), "wb") as wav:
    wav.setparams((2, 2, 48000, 0, "NONE", ""))
    wav.writeframes(np.rint(ab * (29000/np.max(np.abs(ab)))).astype("<i2").tobytes())
