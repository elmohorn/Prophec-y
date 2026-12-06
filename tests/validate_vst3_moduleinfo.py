#!/usr/bin/env python3
"""Validate and normalize JUCE-generated VST3 moduleinfo.json before packaging.

Some generated bundles contain trailing commas in JSON objects/arrays.
Strict hosts may reject these even when the VST3 binary builds successfully.
"""
from __future__ import annotations

import argparse
import json
import re
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", nargs="?", type=Path, default=Path("build-web"))
    parser.add_argument("--platform", choices=("Windows", "Linux"), default="Windows")
    args = parser.parse_args()
    candidates = list(args.build_dir.rglob("Contents/Resources/moduleinfo.json"))
    if len(candidates) != 1:
        raise AssertionError(f"Expected one VST3 moduleinfo.json, found {len(candidates)}")

    path = candidates[0]
    original = path.read_text(encoding="utf-8")
    try:
        data = json.loads(original)
        repaired = False
    except json.JSONDecodeError:
        # Strip only trailing commas immediately before a closing bracket/brace.
        # The final json.loads below is authoritative; never ship malformed JSON.
        # Match quoted strings first so punctuation inside metadata survives.
        tokens = re.compile(r'"(?:[^"\\]|\\.)*"|,(?=\s*[}\]])')
        normalized = tokens.sub(lambda match: "" if match[0] == "," else match[0], original)
        data = json.loads(normalized)
        repaired = True

    assert data.get("Name") == "P6 Core", "Unexpected VST3 module identity"
    classes = data.get("Classes", [])
    assert any(
        item.get("Category") == "Audio Module Class"
        and "Instrument" in item.get("Sub Categories", [])
        and "Synth" in item.get("Sub Categories", [])
        for item in classes
    ), "VST3 instrument class metadata missing"

    contents = path.parent.parent
    if args.platform == "Linux":
        binary = contents / "x86_64-linux" / "P6 Core.so"
    else:
        binary = contents / "x86_64-win" / "P6 Core.vst3"
    assert binary.is_file() and binary.stat().st_size > 100_000, f"Missing VST3 binary: {binary}"
    if repaired:
        path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    assert json.loads(path.read_text(encoding="utf-8")) == data
    print(f"VST3 moduleinfo JSON valid ({'repaired trailing commas' if repaired else 'unchanged'}): {path}")


if __name__ == "__main__":
    main()
