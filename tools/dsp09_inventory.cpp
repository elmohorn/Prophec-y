#include "p6/ParameterMapper.h"
#include "p6/SysexStream.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

int main() {
    std::cout << "id,spread\n";
    for (std::string name : {"factory", "omom"}) {
        std::ifstream file("plugin/assets/presets/sequential_"+name+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file),{}};
        auto bank=p6::decodeP6SysexStream(bytes);
        if (!bank.errors.empty() || bank.entries.size()!=(name=="factory"?500:270)) return 1;
        for (auto& entry:bank.entries) {
            const auto& p=entry.patch;
            const auto m=p6::mapPatchToDSP(p,{});
            if (m.unison && !m.chordMode && m.unisonMode==0)
                std::cout<<name<<'_'<<p.bank*100+p.program<<','<<m.panSpread<<'\n';
        }
    }
}
