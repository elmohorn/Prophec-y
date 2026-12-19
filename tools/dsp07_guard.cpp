// Offline bridge for dsp07_analysis.py. The five levels share the same source.
#include "../plugin/OutputStage.h"
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    if (argc!=2) return 1;
    std::ifstream input(argv[1], std::ios::binary);
    if (!input) return 2;
    constexpr int levels[]{-29,-18,-12,-6,0};
    p6plugin::OutputStage stages[5];
    for (int i=0;i<5;++i) {
        stages[i].prepare(48000,levels[i]);
        stages[i].setProtection(true);
    }
    float x[2];
    int frame=0;
    while (input.read(reinterpret_cast<char*>(x),sizeof(x))) {
        float row[10];
        for (int i=0;i<5;++i) {
            if (frame%128==0) stages[i].beginBlock();
            auto y=stages[i].process(x[0],x[1]);
            for (int c=0;c<2;++c) {
                if (!std::isfinite(y[c]) || std::abs(y[c])>p6plugin::kSafetyPeak) return 3;
                row[2*i+c]=y[c];
            }
        }
        std::cout.write(reinterpret_cast<const char*>(row),sizeof(row));
        ++frame;
    }
    return frame && input.eof() && input.gcount()==0 && std::cout.good() ? 0 : 4;
}
