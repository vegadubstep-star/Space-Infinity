#include "SeamPlan20.h"
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
using namespace infinity::sampleread;
using namespace infinity::sampleread::c20;
int main(int argc,char**argv){
 if(argc!=2)return 2;
 FidelityReader::prepare();
 std::mt19937_64 gen(90488829);
 auto u=[&]{return std::generate_canonical<double,53>(gen);};
 std::mt19937_64 holdGen(453771);
 auto hU=[&]{return std::generate_canonical<double,53>(holdGen);};
 constexpr double pi=3.14159265358979323846;
 const auto train=grid();
 std::ofstream detail("plan-training.csv");
 detail<<"source,mode,observations,violations,mean_accel_db,improved,max_step_db,max_accel_db,max_peak_db,max_abs_energy_db,max_accel_energy_db\n";
 printf("source,kind,selected,train_observations,train_violations,train_mean_accel_db,train_improved,holdout_observations,holdout_violations,holdout_mean_accel_db,holdout_max_step_db,holdout_max_accel_db,holdout_peak_db,holdout_abs_energy_db,holdout_accel_energy_db\n");
 unsigned accepted=0,holdoutFailed=0,observations=0,violations=0;
 for(int k=0;k<63;++k){
  const int kind=k<3?k:(k-3)%6;
  const int rate=k<3?48000:(k%3==0?44100:k%3==1?48000:96000);
  const int n=k<3?(k==0?4800:9600):int(rate*(.09+.12*u()));
  const int start=k==0?0:(k<3?int(.05f*(n-1)):7),end=k==0?n-1:(k<3?int(.95f*(n-1)):n-10);
  std::vector<float> l(n),r(n);
  if(k<3){std::ifstream in(std::string(argv[1])+"/input-"+std::to_string(k)+".raw",std::ios::binary);in.read(reinterpret_cast<char*>(l.data()),n*sizeof(float));in.read(reinterpret_cast<char*>(r.data()),n*sizeof(float));if(!in)return 3;}
  else {
   // New sources, independent of C18 threshold and of trajectory-selection grid.
   const double f1=14+u()*720,f2=15+u()*800,a1=.025+.38*u(),a2=.03+.32*u(),dc=.05+.6*u(),phi1=2*pi*u(),phi2=2*pi*u(),chirp=550*u();
   for(int i=start;i<=end;++i){const double t=double(i-start)/rate,p=double(i-start)/(end-start);
    const double ramp=kind==0?2*p-1:kind==1?std::tanh(6*(p-.5)):kind==2?(p>.7?.8:-.8):kind==3?0:kind==4?std::sin(2*pi*p):std::exp(-18*(1-p));
    l[i]=float(a1*std::sin(2*pi*(f1*t+(kind==0?0:chirp)*t*t)+phi1)+dc*ramp);
    r[i]=float(a2*std::sin(2*pi*(f2*t+(kind==0?0:.7*chirp)*t*t)+phi2)-dc*ramp*.8);
   }
  }
  const Region region{l.data(),r.data(),start,end,double(rate)};
  std::array<Bounds,alternatives> s{},h{};
  unsigned tested=0;
  for(const auto& c:train)tested+=evaluate(region,c,s);
  for(int m=0;m<alternatives;++m){const auto& a=s[m];detail<<k<<','<<m<<','<<a.observations<<','<<a.violations<<','<<(a.observations?a.benefit/a.observations:0.)<<','<<a.improved<<','<<a.step<<','<<a.accel<<','<<a.peak<<','<<a.energy<<','<<a.highEnergy<<'\n';}
  const int selected=choose(s);
  if(selected<0){printf("%d,%d,-1,%u,NA,NA,NA,0,NA,NA,NA,NA,NA,NA,NA\n",k,kind,tested*2);continue;}
  ++accepted;
  // Independent, unseen trajectories and phases. No selection/tuning on
  // these results. Include intermediate host rates and noninteger pitches.
  for(int i=0;i<80;++i){
   const double host=i%4==0?44100:i%4==1?48000:i%4==2?96000:88200;
   if(!evaluate(region,{host,.25+7.75*hU(),hU(),bool(i%2),i%3==0?.15:0.},h))return 4;
  }
  const auto &a=s[selected],&b=h[selected];
  if(b.violations)++holdoutFailed;
  observations+=b.observations;violations+=b.violations;
  printf("%d,%d,%d,%u,%u,%.7g,%u,%u,%u,%.7g,%.7g,%.7g,%.7g,%.7g,%.7g\n",k,kind,selected,a.observations,a.violations,a.benefit/a.observations,a.improved,b.observations,b.violations,b.benefit/b.observations,b.step,b.accel,b.peak,b.energy,b.highEnergy);
  fflush(stdout);
 }
 fprintf(stderr,"regions=63 admitted=%u holdout_failed_regions=%u holdout_observations=%u holdout_violations=%u\n",accepted,holdoutFailed,observations,violations);
}
