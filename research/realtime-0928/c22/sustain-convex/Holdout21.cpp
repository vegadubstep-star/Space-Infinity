#define main train_main
#include "SustainExitProbe.cpp"
#undef main
int main(){
 FidelityReader::prepare();
 std::mt19937_64 gen(88031921);auto u=[&]{return std::generate_canonical<double,53>(gen);};
 puts("source,source_rate,rate,pitch,reverse,phase,moving,fade_ms,affected,event_before,event_after,host_before,host_after,step_db,accel_db,bad_channels,exact_after,peak_db,energy_db,peak_absolute_increase,peak_before,peak_after");
 int cases=0,skipped=0,admitted=0,bad=0;
 for(int id=0;id<48;++id){
  Source src;src.sr=id%3==0?44100:id%3==1?48000:96000;
  const int n=int(src.sr*(.18+.14*u()));src.l.resize(n);src.r.resize(n);
  const double a=.12+.27*u(),b=.13+.24*u(),f=12+2200*u(),g=12+2600*u(),h=2000*u(),d=.45*u(),phi=2*pi*u();
  for(int k=0;k<n;++k){
   const double t=k/src.sr,z=double(k)/n;
   const double shape=id%4==0?2*z-1:id%4==1?std::tanh(6*(z-.5)):id%4==2?(z<.57?-.8:.8):std::sin(6*pi*z);
   src.l[k]=float(a*std::sin(2*pi*(f*t+h*t*t)+phi)+d*shape);
   src.r[k]=float(b*std::cos(2*pi*(g*t+h*.7*t*t))-.7*d*shape);
  }
  src.start=int(n*.02);src.end=int(n*.98);src.loopStart=int(n*(.16+.13*u()));src.loopEnd=int(n*(.60+.16*u()));
  for(int k=0;k<100;++k){
   const double rate=k%4==0?44100:k%4==1?48000:k%4==2?88200:96000,pitch=.25+7.75*u(),phase=-.4+3*u(),fade=1.5+4*u();
   auto r=run(src,rate,pitch,k%2,phase,k%3==0,fade);if(!r.exactOutside){++skipped;continue;}
   ++cases;admitted+=r.affected;bad+=r.hostWorse;
   printf("%d,%.0f,%.0f,%.6g,%d,%.6g,%d,%.6g,%d,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%d,%d,%.8g,%.8g,%.8g,%.8g,%.8g\n",id,src.sr,rate,pitch,k%2,phase,k%3==0,fade,r.affected,r.rawBefore,r.rawAfter,r.hostBefore,r.hostAfter,r.stepDb,r.accelDb,r.hostWorse,r.exactOutside,r.peakDb,r.energyDb,r.peakAbsoluteIncrease,r.absolutePeakBefore,r.absolutePeakAfter);
  }
 }
 fprintf(stderr,"cases=%d skipped_eof=%d admitted=%d bad_channels=%d\n",cases,skipped,admitted,bad);
}
