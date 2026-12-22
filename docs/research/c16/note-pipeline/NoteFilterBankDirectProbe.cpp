#include "NoteFilterBank16.h"
#include <random>
#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <bit>
#include <iomanip>
#include <cstring>
using namespace infinity;
using namespace infinity::filterbank;
namespace {
struct Note{
 SignatureVoice sig;PreparedAnalogueSvf svf,svfCascade;
 double mid[2]{},side[2]{},midCascade[2]{},sideCascade[2]{};
 float cutoff=0,stereoSide=0;
 // Source VoiceState has large independent oscillator and extension data.
 // Approximate stride only: no claim of native structure size.
 std::array<char,2700> simulatedOtherState{};
};
using Notes=std::array<Note,notes>;
void baseline(Notes& v,Frame& f,int mode,const SignatureCoefficients& c){
 for(int n=0;n<notes;n++)if(f.mask&(1u<<n)){
    auto& a=v[n];const int j=2*n;
    float mid=f.audio[j],side=f.audio[j+1],out=0,outSide=0;
    const float sig=f.amount[j],res=f.res[j],fc=f.cutoff[j];
    if(sig>0)a.sig.preFilter(mid,side,sig,c);
    if(mode==0){
       a.cutoff+=f.onePole[j]*(mid*(1+res*.7f)-a.cutoff);out=a.cutoff;
       a.stereoSide+=f.onePole[j]*(side*(1+res*.7f)-a.stereoSide);outSide=a.stereoSide;
    } else {
       a.svf.prepare(f.g[j],1.4142f-res*1.34f);
       if(mode==4)a.svfCascade.prepare(f.g[j],1.4142f);
       auto r=svfStereoPair(a.svf,mid,side,a.mid,a.side,mode==4?0:mode-1);
       if(mode==4)r=svfStereoPair(a.svfCascade,r[0],r[1],a.midCascade,a.sideCascade,0);
       out=r[0];outSide=r[1];
    }
    if(sig>0)a.sig.resonanceBody(out,outSide,sig,mode,res,fc,c);
    f.audio[j]=out;f.audio[j+1]=outSide;
 }
}
template<class T> bool equal(T a,T b){return std::memcmp(&a,&b,sizeof(T))==0;}
void check(const Notes& a,const State& b,const Frame& f,const Frame& g,int s) {
 auto failure=[&](const char* field,int n,int k,auto x,auto y){std::cerr<<"Mismatch "<<s<<" "<<n<<" "<<k<<" "<<field<<" "<<std::setprecision(17)<<x<<" "<<y<<"\n";std::exit(2);};
 for(int n=0;n<notes;++n)for(int k=0;k<2;++k){
    int j=2*n+k;
    const auto& v=a[n];
    #define CHECK(x,y) if(!equal((x),(y))) failure(#x,n,k,(x),(y));
    CHECK(f.audio[j],g.audio[j])
    CHECK(v.sig.pre.dc[k],b.preDc[j])
    CHECK(v.sig.filterBass[k],b.bass[j])
    CHECK(k?v.stereoSide:v.cutoff,b.onePole[j])
    CHECK(k?v.side[0]:v.mid[0],b.z1[j])
    CHECK(k?v.side[1]:v.mid[1],b.z2[j])
    CHECK(k?v.sideCascade[0]:v.midCascade[0],b.z3[j])
    CHECK(k?v.sideCascade[1]:v.midCascade[1],b.z4[j])
    #undef CHECK
 }
}
void reset(Notes& a,State& b,int n) {
 a[n]={};for(int k=0;k<2;++k){int j=2*n+k;b.preDc[j]=b.bass[j]=b.onePole[j]=0;b.z1[j]=b.z2[j]=b.z3[j]=b.z4[j]=0;}
}
void prepare(Frame& f,int n,float mid,float side,float sig,float res,float cutoff,double sr){
 const double pi=3.14159265358979323846;
 const double g=std::tan(pi*cutoff/sr);
 const double damping=1.4142f-res*1.34f;
 const double rec=1/(1+g*(g+damping)),cascade=1/(1+g*(g+double(1.4142f)));
 f.audio[2*n]=mid;f.audio[2*n+1]=side;
 for(int k=0;k<2;++k){int j=2*n+k;f.amount[j]=sig;f.res[j]=res;f.cutoff[j]=cutoff;f.onePole[j]=1.f-std::exp(float(-2*pi*cutoff/sr));f.g[j]=g;f.damp[j]=damping;f.recip[j]=rec;f.cascadeRecip[j]=cascade;}
}
struct CompactInput {
 float mid,side,sig,res,cutoff,pole;double g,damp,recip,cascade;
};
using Input=std::array<CompactInput,notes>;
void baselineDirect(Notes& v,const Input& in,uint32_t mask,float* output,int mode,const SignatureCoefficients& c){
 for(int n=0;n<notes;n++)if(mask&(1u<<n)){
    auto& a=v[n];const int j=2*n;
    float mid=in[n].mid,side=in[n].side,out=0,outSide=0;
    const float sig=in[n].sig,res=in[n].res,fc=in[n].cutoff;
    if(sig>0)a.sig.preFilter(mid,side,sig,c);
    if(mode==0){
       a.cutoff+=in[n].pole*(mid*(1+res*.7f)-a.cutoff);out=a.cutoff;
       a.stereoSide+=in[n].pole*(side*(1+res*.7f)-a.stereoSide);outSide=a.stereoSide;
    } else {
       a.svf.prepare(in[n].g,1.4142f-res*1.34f);
       if(mode==4)a.svfCascade.prepare(in[n].g,1.4142f);
       auto r=svfStereoPair(a.svf,mid,side,a.mid,a.side,mode==4?0:mode-1);
       if(mode==4)r=svfStereoPair(a.svfCascade,r[0],r[1],a.midCascade,a.sideCascade,0);
       out=r[0];outSide=r[1];
    }
    if(sig>0)a.sig.resonanceBody(out,outSide,sig,mode,res,fc,c);
    output[j]=out;output[j+1]=outSide;
 }
}
void inputToFrame(Frame& f,const Input& in,uint32_t mask) {
 f.mask=mask;
 for(int n=0;n<notes;n++)if(mask&(1u<<n)){
    const auto& a=in[n];int j=2*n;
    f.audio[j]=a.mid;f.audio[j+1]=a.side;
    for(int k=0;k<2;k++){
      f.amount[j+k]=a.sig;f.res[j+k]=a.res;f.cutoff[j+k]=a.cutoff;f.onePole[j+k]=a.pole;
      f.g[j+k]=a.g;f.damp[j+k]=a.damp;f.recip[j+k]=a.recip;f.cascadeRecip[j+k]=a.cascade;
    }
 }
}
volatile double sink=0;
struct Result{double mean,p95,p99,max;};
template<int kind> Result bench(const std::vector<Input>& inputs,const std::vector<uint32_t>& masks,int mode,const SignatureCoefficients& c) {
 Notes a{};State b{};Frame f{};
 std::vector<double> ms;const int frameCount=int(inputs.size()),block=512;double result=0.;
 for(int off=0;off<frameCount;off+=block) {
    const auto start=std::chrono::steady_clock::now();
    for(int s=off;s<off+block;s++){
      if constexpr(kind==0) baselineDirect(a,inputs[s],masks[s],f.audio,mode,c);
      else inputToFrame(f,inputs[s],masks[s]);
      if constexpr(kind==1) vector(b,f,mode,c);
      if constexpr(kind==2) scalar(b,f,mode,c);
      for(int j=0;j<channels;++j)result+=f.audio[j];
    }
    ms.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
 }
 sink=result;std::sort(ms.begin(),ms.end());double sum=0;for(auto x:ms)sum+=x;return {sum/ms.size(),ms[(95*ms.size()+99)/100-1],ms[(99*ms.size()+99)/100-1],ms.back()};
}
}
int main() {
 std::mt19937 rng(96872);Notes a{};State b{};SignatureCoefficients c;int mode=1;size_t active=0;
 std::uniform_real_distribution<float> rand(-1.f,1.f),unit(0.f,1.f);
 for(int s=0;s<100000;++s){
   if(s%137==0)mode=rng()%5;
   double sr=s%30000<15000?192000:384000;c.prepare(sr);
   if(s%21==0)reset(a,b,rng()%notes);
   Frame f;f.mask=rng()&0xffffffu;
   for(int n=0;n<notes;++n){
     prepare(f,n,rand(rng),rand(rng),rng()%4?unit(rng):0.,unit(rng)*.95f,30+unit(rng)*20000,sr);
     if(f.mask&(1u<<n))++active;
   }
   auto g=f;baseline(a,f,mode,c);vector(b,g,mode,c);check(a,b,f,g,s);
 }
 std::cout<<"Exact PCM and canonical state for "<<active<<" active note-frames across 100000 internal frames\n";
 std::cout<<"AoS probe stride: "<<sizeof(Note)<<" bytes; SoA bank "<<sizeof(State)<<" bytes\n";
 std::ofstream csv("note-filter-bank-direct.csv");csv<<"notes,rate,mode,scenario,repeat,kind,mean_us,p95_us,p99_us,max_us\n";
 constexpr int blocks=100,frames=blocks*512;
 for(int num:{8,24})for(int rate:{192000,384000})for(int mode=0;mode<=4;mode++)for(int scenario:{0,1,2}){
   c.prepare(rate);std::vector<Input> input(frames);std::vector<uint32_t> masks(frames);
   for(int s=0;s<frames;s++){
     masks[s]=scenario==2? (rng()&((1u<<num)-1)):((1u<<num)-1);
     for(int n=0;n<num;n++){
        Frame p;
        const float fc=scenario==0?7000.f:float(2500+2000*std::sin(s*.0009+n*.31));
        prepare(p,n,rand(rng)*.8f,rand(rng)*.3f,.8f,scenario==0?.2f:.1f+.5f*unit(rng),fc,rate);
        auto& i=input[s][n];int j=2*n;
        i={p.audio[j],p.audio[j+1],p.amount[j],p.res[j],p.cutoff[j],p.onePole[j],p.g[j],p.damp[j],p.recip[j],p.cascadeRecip[j]};
     }
   }
   for(int repeat=0;repeat<2;repeat++)for(int kind:{0,1,1,0}){
      auto r=kind==0?bench<0>(input,masks,mode,c):kind==1?bench<1>(input,masks,mode,c):bench<2>(input,masks,mode,c);
      csv<<num<<','<<rate<<','<<mode<<','<<scenario<<','<<repeat<<','<<kind<<','<<r.mean<<','<<r.p95<<','<<r.p99<<','<<r.max<<'\n';
   }
 }
}
