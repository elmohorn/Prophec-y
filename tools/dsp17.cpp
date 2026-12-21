// Offline transport and MIDI-path audit. Link the unmodified p6core.
#include "p6/P6MidiRouter.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs=std::filesystem;
constexpr int rate=48000;
#define check(ok) do { if (!(ok)) throw std::runtime_error(#ok); } while (false)

P6PatchState tinMan(bool sync) {
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto bank=decodeP6SysexStream(bytes);
    check(bank.errors.empty());
    for(auto& entry:bank.entries) {
        auto& p=entry.patch;
        if(p.bank*100+p.program!=280) continue;
        check(p.name=="Tin Man" && mapPatchToDSP(p,{}).lfo.clockSync);
        for(auto& param:p.rawParameters) if(param.id==91) param.raw=sync;
        check(mapPatchToDSP(p,{}).lfo.clockSync==sync);
        return p;
    }
    throw std::runtime_error("missing program");
}

struct Rig {
    P6Engine engine;
    P6PerformanceScheduler scheduler{engine};
    P6MidiRouter router;
    P6PatchState patch;
    explicit Rig(bool sync):patch(tinMan(sync)) {
        engine.prepare(rate,2);
        scheduler.prepare(rate);
        scheduler.loadPatch(patch);
        scheduler.setMidiStartStopEnabled(true);
        check(scheduler.arpeggiatorEnabled());
    }
    void send(std::initializer_list<std::uint8_t> msg) {
        check(router.process({msg.begin(),msg.size()},patch,scheduler).consumed);
    }
    double phase() const { return engine.lfoPhaseForDiagnostics(); }
    void advance(int n) {
        while(n-->0) static_cast<void>(scheduler.process());
    }
};

void transport(std::ostream& out,bool sync,int source,int bpm) {
    Rig r(sync);
    auto& s=r.scheduler;
    s.setClockSyncMode(source==2 ? ClockSyncMode::MidiClock : ClockSyncMode::Internal);
    r.send({0x90,48,127});
    r.advance(12000);
    const double before=r.phase();
    if(source==0) s.setClockBpm(bpm);
    if(source==1) s.alignToHostPpq(8.,bpm,true);
    if(source==2) r.send({0xfa});
    const double start=r.phase();
    for(int i=0;i<rate;++i) {
        if(source==1 && i%256==0) s.alignToHostPpq(8.+double(i)*bpm/(60*rate),bpm,true);
        if(source==2 && i%(120000/bpm)==0) r.send({0xf8});
        static_cast<void>(s.process());
    }
    const double end=r.phase(), actual=s.clock().bpm();
    const int changed=bpm==120 ? 60 : 120;
    if(source==0) s.setClockBpm(changed);
    for(int i=0;i<rate;++i) {
        if(source==1 && i%256==0)
            s.alignToHostPpq(8.+bpm/60.+double(i)*changed/(60*rate),changed,true);
        if(source==2 && i%(120000/changed)==0) r.send({0xf8});
        static_cast<void>(s.process());
    }
    check(std::abs(s.clock().bpm()-changed)<1.e-6);
    const double afterChange=r.phase();
    check(std::abs(actual-bpm)<1.e-6);
    if(source==1) {
        s.setClockBpm(changed);
        s.setClockSyncMode(ClockSyncMode::Internal);
    }
    if(source==2) r.send({0xfc});
    const double stop=r.phase();
    r.advance(6000);
    const double paused=r.phase();
    if(source==1) s.alignToHostPpq(0.,changed,true);
    if(source==2) r.send({0xfb});
    const char* names[]{"internal","host","midi"};
    out<<sync<<','<<names[source]<<','<<actual<<','<<before<<','<<start<<','<<end
       <<','<<stop<<','<<paused<<','<<r.phase()<<','<<end-start<<','<<changed<<','<<afterChange<<','<<afterChange-end<<'\n';
}

void attack(std::ostream& out,fs::path root,bool sync,int quarter,bool arp) {
    Rig r(sync);
    r.scheduler.setArpeggiatorEnabled(arp);
    const double hz=mapPatchToDSP(r.patch,{}).lfo.rateHz;
    r.advance(int(std::round(.25*quarter*rate/hz)));
    r.send({0xb0,1,58});
    const double before=r.phase();
    r.send({0x90,48,127});
    const double after=r.phase();
    check(after==(sync ? 0. : before));
    p6plugin::OutputStage stage;
    stage.prepare(rate,p6plugin::kNewMasterDb,
        p6plugin::factoryAttenuation("sequential-factory",2,80,r.patch.name));
    stage.setProtection(true);
    std::ofstream file(root/(std::to_string(arp)+"_"+std::to_string(sync)+"_"+std::to_string(quarter)+".raw"),std::ios::binary);
    double sum=0;
    for(int i=0;i<2*rate;++i) {
        auto [l,h]=r.scheduler.process();
        check(std::isfinite(l) && std::isfinite(h));
        auto x=stage.process(l,h);
        for(double y:x) sum+=y*y;
        file.write(reinterpret_cast<const char*>(x.data()),2*sizeof(float));
    }
    file.close();
    check(file.good() && sum>0);
    out<<arp<<','<<sync<<','<<quarter*90<<','<<before<<','<<after<<','<<10*std::log10(sum/(4*rate))<<'\n';
}

int main(int argc,char** argv) {
    if(argc!=2) return 1;
    fs::path root=argv[1];
    fs::create_directories(root);
    std::ofstream t(root/"transport.csv"), a(root/"attacks.csv");
    t<<std::setprecision(12)<<"sync,source,bpm,before,start,after_second,stop,after_pause,resumed,cycles_in_second,changed_bpm,after_change,cycles_second_tempo\n";
    a<<std::setprecision(12)<<"arp,sync,target_degrees,before,after,rms_dbfs\n";
    for(bool sync:{false,true}) {
        for(int source:{0,1,2}) for(int bpm:{60,120,150}) transport(t,sync,source,bpm);
        for(bool arp:{false,true}) for(int q=0;q<4;++q) attack(a,root,sync,q,arp);
    }
}
