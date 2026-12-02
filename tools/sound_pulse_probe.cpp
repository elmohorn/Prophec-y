// Isolate phase-sensitive pulse edge handling. Outputs mono float32.
#include "p6/PolyBLEPOscillator.h"
#include <filesystem>
#include <fstream>
#include <string>
int main(int argc,char**argv){
 if(argc!=2)return 1;
 std::filesystem::create_directories(argv[1]);
 for(int sr:{192000,384000,768000})for(double phase:{0.,.12345}){
  p6::PolyBLEPOscillator o;o.prepare(sr);o.reset(phase);o.setShape(1);o.setFrequency(1760);
  auto path=std::filesystem::path(argv[1])/("pulse_"+std::to_string(sr)+"_"+std::to_string(phase)+".f32");
  std::ofstream f(path,std::ios::binary);
  for(int n=0;n<sr*2;++n){float y=static_cast<float>(o.process());f.write(reinterpret_cast<char*>(&y),4);}
  if(!f)return 2;
 }
}
