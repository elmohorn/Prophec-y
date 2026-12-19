#include "p6/P6Engine.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string>
using namespace p6;
static void check(bool ok) { if(!ok) throw std::runtime_error("DSP04 invariant"); }
static VoiceParams tone() {
    VoiceParams p;
    p.osc1.shape=0;
    p.osc1.level=1;
    p.osc2.level=0;
    p.ampAttack=.020;
    p.ampSustain=1;
    p.ampRelease=1;
    p.ampVelocity=true;
    return p;
}
static VoiceDiagnostics dry() {
    VoiceDiagnostics d;
    d.bypassFilters=true;
    return d;
}
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    const std::string root=argv[1];
    std::filesystem::create_directories(root);
    std::ofstream g(root+"/glide.csv"),v(root+"/velocity.csv"),j(root+"/edges.csv");
    check(g && v && j);
    g<<"rate,factor,mode,gap_ms,start_note,note_50ms,note_100ms,note_200ms\n";
    v<<"rate,factor,velocity,attack_ms,rms_db,peak\n";
    j<<"rate,factor,test,trial,prior_max_step,event_max_step,ratio\n";
    for(int sr:{44100,48000,96000}) for(int factor:{1,2,4,8}) {
        for(int mode=0;mode<4;++mode) for(int gap:{0,50,1200}) {
            P6Voice voice;
            voice.prepare(sr,1,factor);
            auto p=tone();
            p.glideOn=true; p.glideSeconds=.1; p.glideMode=mode;
            voice.setParams(p);
            voice.noteOn(48);
            for(int i=0;i<sr/10;++i) voice.process();
            if(gap) voice.noteOff();
            for(int i=0;i<sr*gap/1000;++i) voice.process();
            voice.noteOn(72);
            const bool jump = (mode & 1) && gap != 0;
            check(voice.currentPitchNote() == (jump ? 72.0 : 48.0));
            g<<sr<<','<<factor<<','<<mode<<','<<gap<<','<<voice.currentPitchNote();
            for(int i=1;i<=sr/5;++i) {
                voice.process();
                if(i==sr/20 || i==sr/10 || i==sr/5) {
                    double expected = jump ? 72.0 : std::min(72.,48.+(mode<2?120.:240.)*i/sr);
                    check(std::abs(voice.currentPitchNote()-expected)<.02);
                    g<<','<<voice.currentPitchNote();
                }
            }
            g<<'\n';
        }
        double lastEnergy=0;
        for(int vel:{1,16,32,64,96,127}) {
            P6Voice voice;
            voice.prepare(sr,1,factor);
            voice.setParams(tone());
            voice.setDiagnostics(dry());
            voice.noteOn(69,vel/127.);
            int attack=0;
            double e=0,peak=0;
            for(int i=0;i<sr/5;++i) {
                auto s=voice.process();
                if(s.ampEnvelope>=.99999 && !attack) attack=i+1;
                if(i>=sr/10) e+=s.dry*s.dry;
                peak=std::max(peak,std::abs(s.dry));
            }
            check(e>lastEnergy && std::abs(attack-sr*.020)<2);
            lastEnergy=e;
            v<<sr<<','<<factor<<','<<vel<<','<<1000.*attack/sr<<','<<10*std::log10(e*10/sr)<<','<<peak<<'\n';
        }
        for(std::string test:{"legato","reset","repeat","steal","tail"}) {
            P6Engine e;
            e.prepare(sr,factor);
            e.setVoiceParams(tone());
            e.setVoiceDiagnostics(dry());
            bool poly=test=="steal" || test=="tail";
            e.setUnison(!poly,0,1);
            e.setKeyMode(test=="reset"?5:2);
            if(poly) for(int note=48;note<54;++note) e.noteOn(note,.8);
            else e.noteOn(48,.8);
            double prev=0;
            auto step=[&] {
                double x=e.process().left;
                check(std::isfinite(x));
                double change=std::abs(x-prev);
                prev=x;
                return change;
            };
            for(int k=0;k<8;++k) {
                for(int i=0;i<sr*(60+3*k)/1000;++i) step();
                if(test=="repeat") e.noteOff(48);
                if(test=="tail") e.noteOff(50+k);
                double prior=0,event=0;
                for(int i=0;i<sr/100;++i) prior=std::max(prior,step());
                if(poly) e.noteOn(54+k,.8);
                else e.noteOn(test=="repeat"?48:60,.8);
                auto notes=e.soundingNotes();
                if(poly) {
                    check(e.activeVoiceCount()==6);
                    int evicted=(test=="tail"?50:48)+k;
                    check(std::find(notes.begin(),notes.end(),evicted)==notes.end());
                    check(std::find(notes.begin(),notes.end(),54+k)!=notes.end());
                } else check(notes[0]==(test=="repeat"?48:60));
                for(int i=0;i<sr/500;++i) event=std::max(event,step());
                check(prior>0);
                j<<sr<<','<<factor<<','<<test<<','<<k<<','<<prior<<','<<event<<','<<event/prior<<'\n';
                if(!poly && test!="repeat") e.noteOff(60);
            }
        }
    }
}
