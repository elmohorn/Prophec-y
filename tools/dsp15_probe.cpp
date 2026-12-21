// Included after DSP-08's performance function in a temporary translation unit.
int disabled;
bool hybrid;
struct Stats {
    double n{}, hp{}, lp{}, crossed{}, input{}, logHp{}, logLp{};
} stats;

void measure(const VoiceSample& out, double input) {
    ++stats.n;
    stats.input+=input*input;
    stats.hp+=out.highPass*out.highPass;
    stats.lp+=out.lowPass*out.lowPass;
    stats.crossed+=out.highPassCutoffHz>out.lowPassCutoffHz;
    stats.logHp+=std::log(out.highPassCutoffHz);
    stats.logLp+=std::log(out.lowPassCutoffHz);
}

int main(int argc,char** argv) {
    if (argc!=5) return 1;
    const std::string key=argv[2], bank=key.substr(0,key.find('_'));
    const int wheel=std::stoi(argv[3]);
    hybrid=std::stoi(argv[4]);
    std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto data=decodeP6SysexStream(bytes);
    if(!data.errors.empty()) return 2;
    for(auto& entry:data.entries) {
        auto& p=entry.patch;
        if(bank+"_"+std::to_string(p.bank*100+p.program)!=key) continue;
        std::vector<int> tests;
        for (int i=0;i<64;++i) tests.push_back(i);
        for (int i:{64,128,192,256,512,768}) tests.push_back(i);
        std::cout<<std::setprecision(12);
        for(int mask:tests) {
            disabled=mask;
            stats={};
            auto dir=fs::path(argv[1])/std::to_string(hybrid)/std::to_string(mask);
            fs::create_directories(dir);
            run(p,bank,wheel,dir,0);
            if (!stats.n) return 3;
            auto db=[](double x){return 10*std::log10(std::max(x/stats.n,1.e-20));};
            std::cout<<','<<hybrid<<','<<mask<<','<<db(stats.input)<<','<<db(stats.hp)
                     <<','<<db(stats.lp)<<','<<100*stats.crossed/stats.n
                     <<','<<std::exp(stats.logHp/stats.n)<<','<<std::exp(stats.logLp/stats.n)<<std::endl;
        }
        return 0;
    }
    return 4;
}
