#include "SustainLoopExit22.h"
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
#include <vector>
#include <cstring>
#include <numeric>
using namespace infinity::sampleread;
constexpr double pi=3.14159265358979323846;
using Pair=std::array<float,2>;
struct Metric{double firstError=0,maxStep=0,maxAccel=0,energy=0,peak=0;};
static double db(double a,double b){return 20*std::log10((a+1.e-10)/(b+1.e-10));}
static Metric measure(const std::vector<Pair>& a,const std::vector<Pair>& continued,int event,int last,int ch){
 Metric m;m.firstError=std::abs(double(a[event][ch])-continued[event][ch]);
 for(int k=event;k<=last;++k){
  const double x=a[k][ch],d=x-a[k-1][ch],dd=d-(a[k-1][ch]-a[k-2][ch]);
  m.maxStep=std::max(m.maxStep,std::abs(d));m.maxAccel=std::max(m.maxAccel,std::abs(dd));m.energy+=x*x;m.peak=std::max(m.peak,std::abs(x));
 }return m;
}
static std::vector<Pair> downsample(const std::vector<Pair>& v,int delay=0){
 // Reference analysis filter only, not the plugin's production oversampler.
 constexpr int radius=48;std::array<double,2*radius+1> h{};double sum=0;
 for(int i=-radius;i<=radius;++i){const double t=double(i);h[i+radius]=(i==0?.22:std::sin(pi*.22*t)/(pi*t))*(.42+.5*std::cos(pi*t/radius)+.08*std::cos(2*pi*t/radius));sum+=h[i+radius];}
 std::vector<Pair> out;
 for(int i=delay;i<int(v.size());i+=4){Pair y{};for(int k=-radius;k<=radius;++k){const int j=std::clamp(i+k,0,int(v.size())-1);for(int ch=0;ch<2;++ch)y[ch]+=float(h[k+radius]/sum)*v[j][ch];}out.push_back(y);}
 return out;
}
struct Source{std::vector<float> l,r;int start,end,loopStart,loopEnd;double sr;};
static bool equal(Pair a,Pair b){return std::memcmp(a.data(),b.data(),sizeof(a))==0;}
struct Result{int affected=0;double rawBefore=0,rawAfter=0,hostBefore=0,hostAfter=0,maxDelta=0,stepDb=0,accelDb=0,peakDb=0,energyDb=0,peakAbsoluteIncrease=0,absolutePeakBefore=0,absolutePeakAfter=0;int hostWorse=0,exactOutside=0;};
static Result run(const Source& src,double rate,double pitch,bool rev,double phase,bool moving,double fadeMs){
 const double sr=rate*4,step0=pitch*src.sr/sr*(rev?-1.:1.),fade=fadeMs*src.sr*.001;
 const int pre=128,len=std::max(2,int(sr*.0015)),n=pre+len+128;
 const double edge=rev?src.loopStart:src.loopEnd,dir=rev?-1.:1.;
 // event next to chosen fractional position relative to outgoing boundary
 double pos=edge-dir*(phase*fade+pre*std::abs(step0));
 // Normalize start to loop region: these tests represent held sustain states.
 FidelityLoop refLoop,loop,continuous;
 SustainLoopExit exit;
 auto* l=src.l.data();auto* r=src.r.data();
 std::vector<Pair> a(n),b(n),c(n);
 double cp=pos;
 bool affected=false,finished=false;
 int exactOutside=0;
 for(int i=0;i<n;++i){
  const double step=step0*(moving?1+.12*std::sin((i-pre)*.007):1.);
  c[i]=continuous.read(l,r,src.loopStart,src.loopEnd,cp,fade,rev,std::abs(step));cp+=step;
  if(i<pre){
   a[i]=refLoop.read(l,r,src.loopStart,src.loopEnd,pos,fade,rev,std::abs(step));
   b[i]=a[i];loop=refLoop;exit.remember(true);
  }else if(pos<src.start||pos>src.end){
   // Actual plugin retires or stops the sample source here; stop analysis at
   // trim end. We do not misrepresent its voice-level retirement fade as raw.
   finished=true;break;
  }else{
   a[i]=FidelityReader::stereo(l,r,src.start,src.end,pos,std::abs(step));
   auto target=a[i];
   const float endGain=endFade(pos,src.start,src.end,step,sr*.0015);
   target[0]*=endGain;target[1]*=endGain;
   b[i]=exit.release(loop,l,r,src.loopStart,src.loopEnd,pos,fade,rev,step,sr,target,src.start,src.end);
   if(i==pre)affected=!equal(a[i],b[i]);
   if(!std::isfinite(b[i][0])||!std::isfinite(b[i][1]))std::abort();
   if(i>=pre+len){if(!equal(target,b[i]))std::abort();++exactOutside;}
  }
  if(i<pre&&!equal(a[i],b[i]))std::abort();
  pos+=step;
 }
 // Most cases have ample natural tail; EOF cases verified by separate test.
 if(finished)return {};
 if(affected&&!equal(b[pre],c[pre]))std::abort();
 auto h0=downsample(a),h1=downsample(b),hc=downsample(c);
 Result result;result.affected=affected;result.exactOutside=exactOutside;
 for(int ch=0;ch<2;++ch){
  const auto x=measure(a,c,pre,pre+len+4,ch),y=measure(b,c,pre,pre+len+4,ch);
  auto j=measure(h0,hc,pre/4,pre/4+len/4+4,ch),k=measure(h1,hc,pre/4,pre/4+len/4+4,ch);
  result.rawBefore=std::max(result.rawBefore,x.firstError);result.rawAfter=std::max(result.rawAfter,y.firstError);
  result.hostBefore=std::max(result.hostBefore,j.firstError);result.hostAfter=std::max(result.hostAfter,k.firstError);
  result.stepDb=std::max(result.stepDb,db(k.maxStep,j.maxStep));result.accelDb=std::max(result.accelDb,db(k.maxAccel,j.maxAccel));
  result.peakAbsoluteIncrease=std::max(result.peakAbsoluteIncrease,k.peak-j.peak);result.absolutePeakBefore=std::max(result.absolutePeakBefore,j.peak);result.absolutePeakAfter=std::max(result.absolutePeakAfter,k.peak);
  result.hostWorse+=db(k.maxAccel,j.maxAccel)>.1;result.peakDb=std::max(result.peakDb,db(k.peak,j.peak));result.energyDb=std::max(result.energyDb, std::abs(10*std::log10((k.energy+1.e-10)/(j.energy+1.e-10))));
 }
 for(int i=0;i<n;++i)for(int ch=0;ch<2;++ch)result.maxDelta=std::max(result.maxDelta,std::abs(double(a[i][ch])-b[i][ch]));
 return result;
}
int main(int argc,char** argv){
 if(argc!=2)return 2;FidelityReader::prepare();
 std::mt19937_64 gen(181551);auto u=[&]{return std::generate_canonical<double,53>(gen);};
 printf("source,rate,pitch,reverse,phase,moving,fade_ms,affected,raw_event_error_before,raw_event_error_after,proxy_host_error_before,proxy_host_error_after,max_delta,proxy_step_regression_db,proxy_accel_regression_db,proxy_accel_worse_channels,exact_after_frames,proxy_peak_increase_db,proxy_abs_energy_change_db,proxy_abs_peak_increase,proxy_peak_before,proxy_peak_after\n");
 unsigned total=0,affected=0,worse=0,exactAfter=0;
 for(int id=0;id<27;++id){
  Source src;src.sr=48000;const int n=id==0?4800:9600;src.l.resize(n);src.r.resize(n);
  if(id<3){std::ifstream in(std::string(argv[1])+"/input-"+std::to_string(id)+".raw",std::ios::binary);in.read(reinterpret_cast<char*>(src.l.data()),n*4);in.read(reinterpret_cast<char*>(src.r.data()),n*4);if(!in)return 3;}
  else {double f=35+1600*u(),g=35+1600*u(),chirp=2000*u(),amp=.1+.3*u(),ramp=.3+.3*u();for(int i=0;i<n;++i){const double t=i/src.sr,z=double(i)/n;
    src.l[i]=float(amp*std::sin(2*pi*(f*t+chirp*t*t)) + ramp*(2*z-1));src.r[i]=float(amp*std::cos(2*pi*(g*t+chirp*t*t*.6)) - ramp*(2*z-1));}}
  src.start=0;src.end=n-1;src.loopStart=n/4;src.loopEnd=n*3/4;
  for(double rate:{44100.,48000.,96000.})for(double pitch:{.25,1.,2.,4.,8.})for(bool reverse:{false,true})for(double phase:{-.25,0.,.15,.5,.85,1.15,3.5})for(bool moving:{false,true})for(double fade:{1.5,4.}){
    auto r=run(src,rate,pitch,reverse,phase,moving,fade);
    printf("%d,%.0f,%.3g,%d,%.2f,%d,%.1f,%d,%.8g,%.8g,%.8g,%.8g,%.8g,%.6g,%.6g,%d,%d,%.6g,%.6g,%.8g,%.8g,%.8g\n",id,rate,pitch,reverse,phase,moving,fade,r.affected,r.rawBefore,r.rawAfter,r.hostBefore,r.hostAfter,r.maxDelta,r.stepDb,r.accelDb,r.hostWorse,r.exactOutside,r.peakDb,r.energyDb,r.peakAbsoluteIncrease,r.absolutePeakBefore,r.absolutePeakAfter);
    ++total;affected+=r.affected;worse+=r.hostWorse;exactAfter+=r.exactOutside;
  }
  fflush(stdout);
 }
 fprintf(stderr,"cases=%u affected=%u proxy_accel_worse_channels=%u exact_after_frames=%u\n",total,affected,worse,exactAfter);
}
