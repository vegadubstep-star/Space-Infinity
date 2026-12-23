#include "SeamContinuation18.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
using namespace infinity::sampleread;
using namespace infinity::sampleread::c18;
int main(int argc,char** argv){
 if(argc!=2)return 2;
 FidelityReader::prepare();
 const std::string root=argv[1];constexpr double pi=3.14159265358979323846;
 std::ofstream meta(root+"/seam-cases.csv");
 meta<<"case,kind,rate,sourceRate,pitch,reverse,sourceLength,span\n";
 int cas=0;
 // Exactly the three native C17 sources and trim region, not arbitrary
 // replacement patches. Synthesis at 4x, no lower-quality reader.
 for(int rate:{44100,48000,96000})for(int kind:{0,1,2})for(int pitch:{1,2,4,8})for(bool reverse:{false,true}){
  constexpr int sourceRate=48000;const int n=kind==0?4800:9600;
  const int start=kind==0?0:int(.05f*float(n-1)),end=kind==0?n-1:int(.95f*float(n-1));
  std::vector<float> l(n),r(n);
  std::ifstream input(root+"/input-"+std::to_string(kind)+".raw",std::ios::binary);
  input.read(reinterpret_cast<char*>(l.data()),n*sizeof(float));input.read(reinterpret_cast<char*>(r.data()),n*sizeof(float));
  if(!input)return 6;
  const double internal=4.*rate,step=double(pitch)*sourceRate/internal,fade=sourceRate*.0015;
  const double speed=reverse?-step:step;
  double position=reverse?end:start;FidelityLoop state;
  std::ofstream raw(root+"/case-"+std::to_string(cas)+".raw",std::ios::binary);
  for(int frame=0;frame<int(internal*.32);++frame){
   const auto ref=state.read(l.data(),r.data(),start,end,position,fade,reverse,step);
   std::array<std::array<float,2>,9> vals;vals.fill(ref);
   for(int mode=0;mode<8;++mode){
     const bool changed=seam(state,l.data(),r.data(),start,end,position,sourceRate,internal,step,reverse,Extension(mode),vals[mode+1]);
     if(!changed&&vals[mode+1]!=ref)return 3;
     if(pitch==1&&vals[mode+1]!=ref)return 4;
     for(float v:vals[mode+1])if(!std::isfinite(v))return 5;
   }
   raw.write(reinterpret_cast<const char*>(vals.data()),sizeof(vals));position+=speed;
  }
  meta<<cas++<<','<<kind<<','<<rate<<','<<sourceRate<<','<<pitch<<','<<reverse<<','<<n<<','<<(end-start-fade)<<'\n';
 }
 printf("%d cases; unchanged guard exact and finite; local sample helper only\n",cas);
}
