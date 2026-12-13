"""Compare freshly prepared, disabled Analog Behavior to a pre-alpha git ref.

Run with python3 tools/compare_analog_bypass.py [baseline-ref] on Linux
with git and a C++20 compiler. Requires the baseline commit in local history.
"""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = sys.argv[1] if len(sys.argv) > 1 else "3645c901fc7abbb11f1a90a2eee7dbbf1aac7dd0"
PROBE = r"""
#include "p6/P6Engine.h"
#include <cstdio>
#include <memory>

int main(int argc, char**) {
    for (int rate : {44100,48000,96000}) for (int os : {1,2,4,8}) {
        auto e = std::make_unique<p6::P6Engine>();
        e->prepare(rate,os);
        p6::VoiceParams p;
        p.lowPass.cutoffControl = 90;
        p.lowPass.resonance = .38;
        p.ampRelease = .1;
        e->setVoiceParams(p);
        e->setPanSpread(.65);
#ifdef ALPHA
        auto s = p6::P6Engine::Behavior::defaults;
        s[0] = argc>1;
        e->setAnalogBehavior(s);
#endif
        for (int i=0; i<rate/2; ++i) {
            if (i==0) e->noteOn(48);
            if (i==rate/10) for (int n : {55,60,64,67,71}) e->noteOn(n,.8);
            if (i==rate/4) for (int n : {55,60,64,67,71}) e->noteOff(n);
            if (i==rate/3) e->noteOff(48);
            const auto out = e->process();
            const double frame[]{out.left,out.right};
            if (std::fwrite(frame,sizeof(double),2,stdout)!=2) return 1;
        }
    }
}
"""


def build(source, target, probe, flags):
    subprocess.run([os.environ.get("CXX", "g++"), "-O2", "-std=c++20", *flags,
                    "-I", source / "include", probe, *sorted((source / "src").glob("*.cpp")),
                    "-o", target], check=True)


with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    probe = tmp / "probe.cpp"
    probe.write_text(PROBE)
    old = tmp / "old"
    old.mkdir()
    archive = tmp / "baseline.tar"
    subprocess.run(["git", "archive", "-o", archive, BASE, "src", "include"], cwd=ROOT, check=True)
    subprocess.run(["tar", "-xf", archive, "-C", old], check=True)
    build(old, tmp / "baseline", probe, [])
    build(ROOT, tmp / "alpha", probe, ["-DALPHA"])
    baseline = subprocess.check_output([tmp / "baseline"])
    disabled = subprocess.check_output([tmp / "alpha"])
    enabled = subprocess.check_output([tmp / "alpha", "on"])
    if len(baseline) != 752400*8 or disabled != baseline or enabled == baseline:
        raise SystemExit("Unexpected length, changed bypass or inaudible model")
    print("PASS 12 configurations, disabled SHA-256", hashlib.sha256(disabled).hexdigest())
