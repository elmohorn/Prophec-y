// Offline sound audit. Build against p6character and p6core, no plugin host.
#include "CharacterFx.h"
#include "p6/P6Engine.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
constexpr double tau=6.283185307179586;
struct Writer {
 std::ofstream manifest;
 std::filesystem::path root;
 Writer(const char* path):root(path){std::filesystem::create_directories(root);manifest.open(root/"runs.csv");manifest<<"file,group,type,sr,mode,freq,amp,os\n";}
 template<class F> void run(std::string group,int type,int sr,std::string mode,double freq,double amp,int os,F render){
  const auto name=group+"_"+std::to_string(type)+"_"+std::to_string(sr)+"_"+mode+"_"+std::to_string(int(freq))+"_"+std::to_string(os)+".f32";
  std::ofstream out(root/name,std::ios::binary);
  for(int n=0;n<sr*2;++n){auto y=render(n);float frame[]{float(y.left),float(y.right)};out.write(reinterpret_cast<char*>(frame),sizeof(frame));}
  manifest<<name<<','<<group<<','<<type<<','<<sr<<','<<mode<<','<<freq<<','<<amp<<','<<os<<'\n';
 }
};
struct Injection{double value{};};
p6::StereoSample inject(void* p,p6::StereoSample) noexcept {double x=static_cast<Injection*>(p)->value;return{x,x};}
int main(int argc,char**argv){
 if(argc<2)return 1;Writer w(argv[1]);
 if(argc==3){
  for(int kind=0;kind<4;++kind){
   p6::P6Engine a,b;a.prepare(48000,2);b.prepare(48000,2);p6::VoiceParams v;v.osc2.level=0;v.ampSustain=1;a.setVoiceParams(v);b.setVoiceParams(v);a.noteOn(69);b.noteOn(69);
   w.run("engine_edit",kind,48000,"paired",440,.5,2,[&](int n){if(n==48000){if(kind==0)a.setProgramVolume(.5);if(kind==1)a.setDistortion(.5);if(kind==2){v.lowPass.cutoffControl=80;a.setVoiceParams(v);}if(kind==3){v.osc1.shape=1;a.setVoiceParams(v);}}auto x=a.process(),y=b.process();return p6::StereoSample{x.left-y.left,x.right-y.right};});
  }
  for(int type=1;type<=9;++type)for(auto mode:{"tone","impulse","bypass"}){
   p6::P6Effects fx;fx.prepare(48000);p6::P6EffectsSettings s;s.enabled=true;s.b.type=static_cast<p6::P6EffectType>(type);s.b.mix=.5;s.b.primary=type<=2?.1: .5;s.b.secondary=.5;fx.setSettings(s);
   w.run("standard",type,48000,mode,997,.25,0,[&](int n){double x=.25*std::sin(tau*997*n/48000+.7);if(std::string(mode)=="impulse")x=n==24000?.25:0;if(std::string(mode)=="bypass"&&n==48000){s.enabled=false;fx.setSettings(s);}auto y=fx.process(x,x);return p6::StereoSample{y.left,y.right};});
  }
  for(int type=1;type<7;++type)for(int autoLevel:{0,1}){
   p6plugin::CharacterFx fx;fx.prepare(48000);p6plugin::CharacterState s;s.type=type;s.autoLevel=autoLevel;fx.setState(s);
   w.run("dynamics",type,48000,std::to_string(autoLevel),997,.25,0,[&](int n){double x=(n<48000?.03:.3)*std::sin(tau*997*n/48000);fx.advanceRoute();return fx.process({x,x});});
  }
  return 0;
 }
 for(int sr:{44100,48000,96000})for(int type=0;type<7;++type)for(auto mode:{"default","wet","hot","silence","impulse"})for(int f:{997,7001}){
  if((std::string(mode)=="silence"||std::string(mode)=="impulse")&&f!=997)continue;
  p6plugin::CharacterFx fx;fx.prepare(sr);p6plugin::CharacterState s;s.type=type;
  auto& v=type>=2&&type<=5?s.custom[type-2]:s.tube;
  if(std::string(mode)=="wet"||std::string(mode)=="hot"){v[5]=1;s.rotary[3]=1;}
  if(std::string(mode)=="hot"){v[0]=.9; if(type==5)v[1]=.9;}
  fx.setState(s);
  w.run("character",type,sr,mode,f,.25,0,[&](int n){double x=.25*std::sin(tau*f*n/sr);if(std::string(mode)=="silence")x=0;if(std::string(mode)=="impulse")x=n==sr/2?.25:0;fx.advanceRoute();return fx.process({x,x});});
 }
 for(int sr:{44100,48000,96000})for(int os:{1,2,4,8})for(int f:{997,7001})for(double d:{0.,.5,1.}){
  p6::P6Engine e;e.prepare(sr,os);e.setDistortion(d);Injection x;e.setCharacterInsert(&x,inject,true);
  w.run("distortion",int(d*100),sr,"sine",f,.25,os,[&](int n){x.value=.25*std::sin(tau*f*n/sr);return e.process();});
 }
 for(int sr:{44100,48000,96000})for(int os:{1,2,4,8})for(int note:{45,69,93})for(int mode=0;mode<5;++mode){
  p6::P6Engine e;e.prepare(sr,os);p6::VoiceParams v;v.osc2.level=0;v.ampAttack=.005;v.ampSustain=1;v.ampRelease=.1;
  v.osc1.shape=mode==0?0:mode==2?1:.5;
  if(mode==3){v.sync=true;v.osc1.semitones=19;}
  if(mode==4){v.lowPass.resonance=.95;v.lowPass.cutoffControl=100;}
  e.setVoiceParams(v);e.noteOn(note,1);
  w.run("engine",mode,sr,std::to_string(note),440*std::pow(2.,(note-69)/12.),.5,os,[&](int){return e.process();});
 }
 // Paired controls isolate the exact edit-induced difference from normal waveform motion.
 for(int type:{1,6}){
  p6plugin::CharacterFx a,b;a.prepare(48000);b.prepare(48000);p6plugin::CharacterState s;s.type=type;a.setState(s);b.setState(s);
  w.run("automation",type,48000,"output_step",997,.25,0,[&](int n){if(n==48000){s.tube[6]=1;s.rotary[4]=1;a.setState(s);}double x=.25*std::sin(tau*997*n/48000+.7);a.advanceRoute();b.advanceRoute();auto ya=a.process({x,x}),yb=b.process({x,x});return p6::StereoSample{ya.left-yb.left,ya.right-yb.right};});
 }
}
