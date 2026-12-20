#include "p6/P6Engine.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace p6;
int main() {
    std::cout<<"profile,glide,note_index,slot,hz,cents,rms_db\n";
    for (int profile:{0,1,2,3}) for (int glide:{-1,0,1,2,3}) {
        if (profile && glide>=0) continue;
        P6Engine e;
        e.prepare(48000,2);
        VoiceParams p;
        p.osc1.shape=0;
        p.osc1.level=1;
        p.osc2.level=0;
        p.ampAttack=.001;
        p.ampSustain=1;
        p.ampRelease=.005;
        p.glideOn=glide>=0;
        p.glideMode=std::max(0,glide);
        p.glideSeconds=.12;
        e.setVoiceParams(p);
        VoiceDiagnostics d;
        d.bypassFilters=true;
        e.setVoiceDiagnostics(d);
        e.setPanSpread(1);
        e.setSlop(profile==1 || profile==2 ? .25 : 0.,profile==2 ? SlopMode::Vintage : SlopMode::Standard);
        if (profile==3) {
            auto settings=P6Engine::Behavior::defaults;
            settings[P6Engine::Behavior::Enabled]=1.f;
            e.setAnalogBehavior(settings);
        }
        for (int k=0;k<12;++k) {
            int note=(glide>=0 && k%2==0) ? 57 : 69;
            e.noteOn(note,1.);
            auto slots=e.soundingNotes();
            int slot=0;
            while(slot<6 && slots[slot]!=note) ++slot;
            if (slot>=6) throw std::runtime_error("missing note");
            double last=0, first=0, end=0, energy=0;
            int crossings=0;
            for (int i=0;i<24000;++i) {
                if (i==21600) e.noteOff(note);
                auto [l,r]=e.process();
                double x=l+r;
                if (i>=9600 && i<21600) {
                    energy+=l*l+r*r;
                    if (x>=0 && last<0) {
                        end=i-x/(x-last);
                        if (!crossings++) first=end;
                    }
                }
                last=x;
            }
            if (crossings<2 || e.activeVoiceCount()) throw std::runtime_error("invalid probe");
            double hz=(crossings-1)*48000./(end-first);
            std::cout<<profile<<','<<glide<<','<<k<<','<<slot+1<<','<<hz<<','
                     <<1200*std::log2(hz/(note==69?440.:220.))<<','<<10*std::log10(energy/24000)<<'\n';
        }
    }
}
