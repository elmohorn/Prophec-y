"""Merge completed factory audit shards and report scoped output measurements."""
import argparse
import csv
import json
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--profile", choices=["Default", "ReferenceA09"], required=True)
parser.add_argument("--output", type=Path, required=True)
parser.add_argument("inputs", nargs="+", type=Path)
args = parser.parse_args()
rows = [row for source in args.inputs for row in csv.DictReader(source.open())]
baseline = [row for row in rows if row["device"] == "0"]
assert len(baseline) == 1500
assert {(int(row["preset"]), int(row["voices"])) for row in baseline} == {
    (preset, voices) for preset in range(500) for voices in (1, 3, 6)
}
keys = ("preset", "voices", "velocity", "unison", "device", "position")
assert len({tuple(row[key] for key in keys) for row in rows}) == len(rows)
args.output.mkdir(parents=True, exist_ok=True)
with (args.output / "measurements.csv").open("w", newline="") as output:
    writer = csv.DictWriter(output, fieldnames=list(rows[0]))
    writer.writeheader()
    writer.writerows(rows)
summary = {"profile": args.profile, "sample_rate": 48000, "oversampling": 2,
           "master_db": -29, "baseline_seconds": 1, "chain_seconds": 2}
for group, selected in (("baseline", baseline), ("chain", [r for r in rows if r["device"] != "0"])):
    audible = [r for r in selected if float(r["rms_dbfs"]) > -100]
    summary[group] = {
        "cases": len(selected),
        "nonfinite_cases": sum(r["finite"] != "1" for r in selected),
        "sample_peak_at_or_above_zero": sum(float(r["peak_dbfs"]) >= 0 for r in selected),
        "highest_peak": max(selected, key=lambda r: float(r["peak_dbfs"])),
        "worst_mono_ratio_above_minus100_dbfs": min(audible, key=lambda r: float(r["mono_loss_db"])),
        "silent_presets": sorted({(int(r["preset"]), r["name"]) for r in selected if float(r["peak_dbfs"]) <= -299}),
    }
(args.output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
print(json.dumps(summary, indent=2))
