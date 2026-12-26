#include "PadLiftedStage0928.h"
#include "StereoCircuitKernels.h"
#include "VoiceExtensions.h"
#include <optional>
#include <random>
#include <iostream>
#include <chrono>
#include <cstring>
#include <cassert>
using namespace infinity;
template<size_t I>using Field=std::conditional_t<I==57,MusicalDrive,std::conditional_t<I==62||I==63,AnalogueColourSettings,float>>;
template<size_t...I>auto frameType(std::index_sequence<I...>)->std::tuple<Field<I>...>;
using Frame=decltype(frameType(std::make_index_sequence<64>{}));
using Frames=std::array<std::optional<Frame>,256>;
using Age=padlift0928::Age;
struct Result{float l=0,r=0,cutoff=0,resonance=0;double inputPower=0,outputPower=0;bool written=false;};
struct Voice {float cutoff=0,stereoSide=0,lastL=0,lastR=0,tailL=.04f,tailR=-.05f; double dcInput[2]{},dcOutput[2]{};SignatureVoice signature;AnalogueColour colour,voltageColour;SecondaryFilter secondaryFilter;struct {float tuneA=.37f;} calibration;int declickRemaining=39,declickLength=39;};
void reference(const Frames& frames,int n,const std::array<Age,256>& age,Voice& v,postsoa::OwnedBank& post,std::array<Result,256>& out,const SignatureCoefficients& sc,const SecondaryFilterSettings& secondary,bool stereoFilters,bool voiced,bool matchFilter,bool refined,bool studioFlow,double dcCoefficient,float driveAmount){
 for(int j=0;j<n;++j){
  const auto a=age[j];const auto& f=*frames[j];
  const auto& preFilterDrive=std::get<10>(f);const auto& character=std::get<14>(f);const auto& voiceSignature=std::get<16>(f);
  const auto& density=std::get<17>(f);const auto& voiceStereo=std::get<21>(f);const auto& voltageBlend=std::get<23>(f);
  const auto& warmthDrive=std::get<34>(f);const auto& warmthBias=std::get<35>(f);const auto& warmthCentre=std::get<36>(f);const auto& warmthScale=std::get<37>(f);
  const auto& inputColour=std::get<57>(f);const auto& colour=std::get<62>(f);const auto& voltageColour=std::get<63>(f);
  float raw=a.raw,rawSide=a.side,rawSub=a.sub,bypass=a.bypass,bypassSide=a.bypassSide,foundation=a.foundation;
  float voiceFc=a.fc,voiceOnePole=a.pole,voiceRes=a.res,level=a.level;
  if(voiceSignature>0)v.signature.preFilter(raw,rawSide,voiceSignature,sc);
  const float sourceCircuitScale=1.f;
  if(character>0.0f){
    if(stereoFilters){const float l=(infinity::floatTanh((raw+rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale,r=(infinity::floatTanh((raw-rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*((l+r)*.5f-raw);rawSide+=character*((l-r)*.5f-rawSide);}
    else{const float warmed=(infinity::floatTanh(raw*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*(warmed-raw);rawSide+=character*(infinity::floatTanh(rawSide*sourceCircuitScale*warmthDrive)*warmthScale/sourceCircuitScale-rawSide);}
  }
  if(preFilterDrive>0){
    if(refined){const float l=inputColour.process((raw+rawSide)*sourceCircuitScale)/sourceCircuitScale,r=inputColour.process((raw-rawSide)*sourceCircuitScale)/sourceCircuitScale;raw=.5f*(l+r);rawSide=.5f*(l-r);}
    else{const auto saturate=[&](float x){return std::tanh(x*std::get<58>(f))*std::get<59>(f)+(studioFlow?(x-std::tanh(x))*(1-preFilterDrive):0);};const float l=saturate(raw+rawSide),r=saturate(raw-rawSide);raw=.5f*(l+r);rawSide=.5f*(l-r);}
  }
  v.cutoff+=voiceOnePole*(raw*(1+voiceRes*0.7f)-v.cutoff);float filtered=v.cutoff;
  v.stereoSide+=voiceOnePole*(rawSide*(stereoFilters?1+voiceRes*.7f:1)-v.stereoSide);float filteredSide=v.stereoSide;
  if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,0,voiceRes,voiceFc,sc);
  v.secondaryFilter.process(filtered,filteredSide,secondary);
  if(character>0.0f){float channels[]{filtered+filteredSide,filtered-filteredSide};for(size_t c=0;c<2;++c){const float input=channels[c];channels[c]=input-v.dcInput[c]+dcCoefficient*v.dcOutput[c];v.dcInput[c]=input;v.dcOutput[c]=channels[c];}filtered=.5f*(channels[0]+channels[1]);filteredSide=.5f*(channels[0]-channels[1]);}
  if(a.mod5!=0){const float ratio=(1.0f+9.0f*std::clamp(driveAmount+.45f*a.mod5,0.f,1.f))/(1.0f+9.0f*driveAmount);filtered=std::tanh(filtered*ratio);filteredSide=std::tanh(filteredSide*ratio);}
  float body=filtered+rawSub+bypass;if(foundation!=0)body+=foundation;
  const float voltageL=body+filteredSide+bypassSide,voltageR=body-filteredSide-bypassSide;
  auto& result=out[j];
  if(matchFilter){float inputMid=raw+rawSub+bypass;if(foundation!=0)inputMid+=foundation;const double powerWeight=double(level)*level;result.inputPower+=powerWeight*(inputMid*inputMid+(rawSide+bypassSide)*(rawSide+bypassSide));result.outputPower+=powerWeight*(double(voltageL)*voltageL+double(voltageR)*voltageR)*.5;}
  float voiceL=voltageL*level,voiceR=voltageR*level;
  if(voltageBlend<.999999f){const auto x=infinity::colourPair(v.colour,colour,voiceL,voiceR);voiceL=x[0];voiceR=x[1];}
  if(voltageBlend>.000001f){const float circuitScale=1.f;const auto x=infinity::colourPair(v.voltageColour,voltageColour,voltageL*circuitScale,voltageR*circuitScale);const float colouredL=x[0]*(level/circuitScale),colouredR=x[1]*(level/circuitScale);voiceL+=voltageBlend*(colouredL-voiceL);voiceR+=voltageBlend*(colouredR-voiceR);}
  const postsoa::Controls pc(voiceSignature,density);
  postsoa::scalarOwnedOne(post,0,voiceL,voiceR,a.centre,voiced,pc,sc);
  if(voiceStereo>0){const float balance=voiceStereo*std::clamp(v.calibration.tuneA,-1.f,1.f);voiceL*=1-balance;voiceR*=1+balance;}
  if(v.declickRemaining>0){const float t=1-float(v.declickRemaining)/float(v.declickLength);voiceL=voiceL*t+v.tailL*(1-t);voiceR=voiceR*t+v.tailR*(1-t);--v.declickRemaining;}
  v.lastL=voiceL;v.lastR=voiceR;result.l=voiceL;result.r=voiceR;result.written=true;
 }
}
bool states(const Voice& a,const Voice& b,const postsoa::OwnedBank& c,const postsoa::OwnedBank& d){
 auto samec=[](const AnalogueColour& u,const AnalogueColour& v){return u.memory==v.memory&&u.input==v.input&&u.output==v.output;};
 auto& s=a.secondaryFilter;auto& t=b.secondaryFilter;
 bool sec=s.weights==t.weights&&s.g==t.g&&s.k==t.k&&s.active==t.active&&s.fresh==t.fresh;
 for(int j=0;j<2;++j)sec&=s.channel[j].ic1==t.channel[j].ic1&&s.channel[j].ic2==t.channel[j].ic2;
 return a.cutoff==b.cutoff&&a.stereoSide==b.stereoSide&&a.lastL==b.lastL&&a.lastR==b.lastR&&a.declickRemaining==b.declickRemaining&&
 a.dcInput[0]==b.dcInput[0]&&a.dcInput[1]==b.dcInput[1]&&a.dcOutput[0]==b.dcOutput[0]&&a.dcOutput[1]==b.dcOutput[1]&&
 a.signature.pre.dc==b.signature.pre.dc&&a.signature.filterBass==b.signature.filterBass&&a.signature.post.dc==b.signature.post.dc&&
 samec(a.colour,b.colour)&&samec(a.voltageColour,b.voltageColour)&&sec&&
 c.bass==d.bass&&c.mud==d.mud&&c.air==d.air&&c.dcIn==d.dcIn&&c.dcOut==d.dcOut&&c.postDc==d.postDc;
}
int main(){
 std::mt19937 gen(923873);auto rand=[&]{return float(gen()>>8)*(1.f/16777215.f);};auto sym=[&]{return 2.f*rand()-1.f;};
 uint64_t samples=0,checks=0; double refMs=0.,liftMs=0.;
 auto clock=[](){return std::chrono::steady_clock::now();};
 for(int sr:{176400,192000,384000})for(int scenario=0;scenario<24;++scenario){
  std::array<Voice,24> ref{},test{};std::array<postsoa::OwnedBank,24> po{},pt{};SignatureCoefficients sc;sc.prepare(sr);
  for(int i=0;i<24;++i){po[i].low=.013;po[i].mid=.038;po[i].high=.08;po[i].dc=.9998;ref[i].signature.pre.dc[2]=.01f;ref[i].signature.pre.dc[3]=-.015f;test[i]=ref[i];pt[i]=po[i];}
  const bool stereo=scenario%2,voiced=scenario%3,match=scenario%4,refined=scenario%5!=0,studioFlow=refined||scenario%2;const double dc=std::exp(-6.283185307*3/sr);
  for(int block=0;block<24;++block){
   padlift0928::Controls tape;Frames frames;int n=block%3==0?256:block%3==1?127:1+gen()%256;
   auto sf=SecondaryFilterSettings::prepare((scenario/4+block/3)%4,sr,2500.f+4500.f*rand(),rand());
   for(int j=0;j<n;++j){auto& f=frames[j].emplace();float u=scenario%3==0?.28f:scenario%3==1?rand():j%4==0?0.f:rand();
     std::get<10>(f)=j%17==0?0.f:u;std::get<14>(f)=scenario%3==0?.3f:j%3?u:0;std::get<16>(f)=u*.9f;std::get<17>(f)=.3f;std::get<21>(f)=u;std::get<23>(f)=scenario%4==0?0.f:scenario%4==1?1.f:u;
     std::get<34>(f)=1+u;std::get<35>(f)=.03f*u;std::get<36>(f)=std::tanh(std::get<35>(f));std::get<37>(f)=1/std::tanh(std::get<34>(f));std::get<57>(f).configure(u,18);
     std::get<58>(f)=1+u*12;std::get<59>(f)=1/std::tanh(std::get<58>(f));std::get<62>(f)=AnalogueColourSettings::make(u*.08f,u*.1f,u*.05f,u*.03f,sr);std::get<63>(f)=AnalogueColourSettings::voltage(u*.05f,u*.08f,u*.1f,u*.03f,sr,.6f+u);
   }
   tape.prepare(frames,n,refined);
   for(int i=0;i<24;++i){
    padlift0928::NoteScratch work{};std::array<Result,256> a{},b{};
    for(int j=0;j<n;++j){auto& x=work.age[j];x={sym(),sym(),sym()*.1f,sym()*.2f,sym()*.2f,sym()*.05f,100.f+12000.f*rand(),.0005f+.4f*rand(),rand()*.95f,j%3?sym():0.f,rand()*.14f,rand(),true};}
    auto baseline=[&](){auto t=clock();reference(frames,n,work.age,ref[i],po[i],a,sc,sf,stereo,voiced,match,refined,studioFlow,dc,.4f);refMs+=std::chrono::duration<double,std::milli>(clock()-t).count();};
    // Lifted stage consumes/modifies its packet; put original immutable ages
    // in the scalar reference when it follows the lifted call.
    const auto original=work.age;
    auto candidate=[&](){auto t=clock();bool ok=padlift0928::render(frames,n,tape,work,test[i],pt[i],b,sc,sf,stereo,voiced,match,refined,studioFlow,dc,.4f,[]{return true;});liftMs+=std::chrono::duration<double,std::milli>(clock()-t).count();if(!ok)std::abort();};
    if((scenario+block+i)%2){candidate();work.age=original;baseline();}else{baseline();candidate();}
    for(int j=0;j<n;++j){if(std::memcmp(&a[j].l,&b[j].l,sizeof(float))||std::memcmp(&a[j].r,&b[j].r,sizeof(float))||std::memcmp(&a[j].inputPower,&b[j].inputPower,sizeof(double))||std::memcmp(&a[j].outputPower,&b[j].outputPower,sizeof(double))||a[j].written!=b[j].written){std::cerr<<"mismatch "<<sr<<" "<<scenario<<" "<<block<<" "<<i<<" "<<j<<" "<<a[j].l<<" "<<b[j].l<<"\n";return 1;}}
    if(!states(ref[i],test[i],po[i],pt[i])){std::cerr<<"state mismatch "<<sr<<" "<<scenario<<" "<<block<<" "<<i<<"\n";return 2;}
    samples+=n;++checks;
   }
  }
 }
 std::cout<<"exact output ages "<<samples<<" components "<<2*samples<<" match powers "<<2*samples<<" state checks "<<checks<<" ref_ms "<<refMs<<" lift_ms "<<liftMs<<"\n";
}
