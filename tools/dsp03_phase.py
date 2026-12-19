"""Prepare a temporary P6Voice source for the two-voice 088 phase control."""
from pathlib import Path
import sys
src=Path('src/P6Voice.cpp').read_text()
anchor='    osc1_.prepare(sampleRate_);'
assert src.count(anchor)==1
probe="""    // Change only the second voice's VCO phases, retaining all RNG seeds.
    if (seed == 0x9e3779b9u * 2u) {
        initialPhase1_ = std::fmod(initialPhase1_ + ::phaseOffset, 1.);
        initialPhase2_ = std::fmod(initialPhase2_ + ::phaseOffset, 1.);
    }
"""
Path(sys.argv[1]).write_text('extern double phaseOffset;\n'+src.replace(anchor,probe+anchor))
