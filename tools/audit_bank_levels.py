"""Run from the repository root with the renderer path and an output directory."""

import argparse
import csv
import math
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from scipy.signal import firwin, resample_poly


def db(value):
    return round(20 * math.log10(max(value, 1e-12)), 4)


def measure(case):
    bank, index, rate, seconds, device, position = case[:6]
    wheel, auto = case[6:]
    source = Path("plugin/assets/presets") / f"sequential_{bank}.syx"
    with tempfile.TemporaryDirectory() as folder:
        audio = Path(folder) / "audio.f32"
        command = [args.renderer, source, *map(str, case[1:6]), audio, str(wheel), str(auto)]
        if args.factory_trims:
            command.append(f"sequential-{bank}")
        name = subprocess.check_output(
            command,
            text=True,
        ).strip()
        x = np.fromfile(audio, dtype=np.float32).reshape(-1, 2).astype(float)
    if len(x) != rate * seconds or not np.isfinite(x).all():
        raise ValueError(case)
    if seconds == 60:
        return long_peak(case, name, x)
    # Continue the final sample at the right boundary to avoid a synthetic
    # cut to zero. Discard the padding after band-limited interpolation.
    padded = np.pad(x, ((0, 32), (0, 0)), mode="edge")
    peak = max(np.max(np.abs(resample_poly(ch, 8, 1)[: 8 * len(x)])) for ch in padded.T)
    return (
        *case,
        name,
        db(np.abs(x).max()),
        db(max(peak, np.abs(x).max())),
        db(np.sqrt(np.mean(x * x))),
        db(np.abs(x.mean(axis=0)).max()),
    )


def long_peak(case, name, x):
    rate = case[2]
    # Longer interpolation filter for the close-to-full-scale cases.
    taps = firwin(1025, 1 / 8, window=("kaiser", 10))
    padded = np.pad(x, ((64, 64), (0, 0)), mode="edge")
    padded[:64] = 0
    peak = np.abs(x).max()
    for start in range(0, len(x), rate):
        for channel in padded[start : start + rate + 128].T:
            block = resample_poly(channel, 8, 1, window=taps)[512:-512]
            peak = max(peak, np.abs(block).max())
    hot = np.flatnonzero(np.abs(x).max(axis=1) >= 1)
    return (
        *case,
        name,
        db(np.abs(x).max()),
        db(peak),
        len(hot),
        round(hot[0] / rate, 6) if len(hot) else "",
        round(np.abs(x).argmax() // 2 / rate, 6),
    )


def run(name, cases):
    rows = []
    with (args.output / name).open("w", newline="") as f, ThreadPoolExecutor(
        args.workers
    ) as pool:
        writer = csv.writer(f, lineterminator="\n")
        header = "bank index rate seconds device position wheel auto_level name sample_dbfs estimated_dbtp"
        extra = (
            "hot_frames first_hot_s peak_s"
            if cases[0][3] == 60
            else "rms_dbfs mean_dbfs"
        )
        writer.writerow((header + " " + extra).split())
        for row in pool.map(measure, cases):
            writer.writerow(row)
            rows.append(row)
            f.flush()
    return rows


def sustained(expand=False):
    cases = [
        ("factory", 481, rate, 60, 6, 1, 0, auto)
        for rate in (44100, 48000, 96000)
        for auto in (0, 1)
    ]
    cases += [("factory", 481, 48000, 60, d, p, 0, 0) for d, p in [(0, 1), (6, 0)]]
    cases += [
        ("omom", 269, 48000, 60, d, 1, 1, auto) for d, auto in [(0, 0), (6, 0), (6, 1)]
    ]
    if expand:
        cases.extend(("omom", 269, rate, 60, 6, 0, 1, 0) for rate in (44100, 96000))
        for bank, index, wheel in [("factory", 481, 0), ("omom", 269, 1)]:
            for device in range(1, 7):
                for position in (0, 1):
                    case = (bank, index, 48000, 60, device, position, wheel, 0)
                    if case not in cases:
                        cases.append(case)
    return run("sustained.csv", cases)


def followup():
    cases = [
        ("factory", 481, rate, 20, 6, 1, 0, auto)
        for rate in (44100, 48000, 96000)
        for auto in (0, 1)
    ]
    cases += [
        ("omom", i, 48000, 10, 0, 1, wheel, 0)
        for i in (14, 31, 265, 266, 267, 269)
        for wheel in (0, 1)
    ]
    return run("followup.csv", cases)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--workers", type=int, default=4)
    parser.add_argument("--factory-trims", action="store_true",
                        help="Apply the bundled library calibration instead of raw SysEx levels")
    parser.add_argument("--headroom-only", action="store_true",
                        help="Run the expanded 60-second matrix only")
    args = parser.parse_args()
    args.renderer = args.renderer.resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    if args.headroom_only:
        sustained(expand=True)
        raise SystemExit(0)
    cases = [
        (b, i, 48000, 2, 0, 1, 0, 0)
        for b, n in [("factory", 500), ("omom", 270)]
        for i in range(n)
    ]
    bank = run("banks.csv", cases)
    loud = sorted(bank, key=lambda row: row[10], reverse=True)[:8]
    run(
        "extended.csv",
        [
            (b, i, 48000, 8, d, p, 0, 0)
            for b, i, *_ in loud
            for d in range(7)
            for p in ([0, 1] if d else [1])
        ],
    )
    run("wheel.csv", [(*case[:6], 1, 0) for case in cases])
    followup()
    sustained()
