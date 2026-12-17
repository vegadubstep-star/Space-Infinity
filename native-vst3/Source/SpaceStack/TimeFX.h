#pragma once
// Inside fx5. All delay memory is reserved at prepare time.
inline double cycle(double t){return t-std::floor(t);}
#include "GatePresets.inc"
inline double patternPoint(int pattern,int i){
 static constexpr unsigned masks[]={0x5555,0xaaaa,0x1111,0x4444,0x3333,0x7777,0x4929,0x2493,0x5a55,0x555f,0x1b1b,0x333f,0x4545,0x6969,0x5757,0x3555};
 i&=63;
 // Gallop follows the same short, short, held rhythm as Hard Gallop.
 if(pattern==10)return gateLevel(3,i)>0?1.:0.;
 if(pattern<16)return (masks[pattern]>>(i/4))&1;
 double t=cycle(i/16.);
 switch(pattern){case 16:return .5-.5*std::cos(2*pi*t);case 17:return t;case 18:return std::exp(-5*t);default:return clip((t-.08)*1.9);}
}
inline double gateShape(const V& p,double phase){
 double t=cycle(phase)*64;int i=int(t);double f=t-i;
 auto point=[&](int j){return p[2]==20?p[10+(j&63)]*.01:patternPoint(int(p[2]),j);};
 double a=point(i),b=point(i+1);double u=clip((f-1+p[5]*.01)/std::max(.0001,p[5]*.01));return a+(b-a)*u*u*(3-2*u);
}
inline double beats(int n){static const double b[]={0,.125,.25,.375,1./6,.5,.75,1./3,1,1.5,2./3,2,4};return b[std::clamp(n,0,12)];}
struct Ring{
 std::vector<float> b;int pos=0;
 // Only suspend after every cell has been overwritten below the floor.
 static constexpr double silenceFloor=1.e-12;
 size_t quietWrites=0;
 bool trackSilence=false;
 void init(int n,bool track=false){b.assign(n+8,0);pos=0;trackSilence=track;quietWrites=b.size();}
 static bool quiet(double x) noexcept{return std::abs(x)<=silenceFloor;}
 bool silent() const noexcept{return quietWrites>=b.size();}
 void put(double x){
  b[pos]=float(x);
  if(trackSilence){if(!quiet(b[pos]))quietWrites=0;else if(quietWrites<b.size())++quietWrites;}
  if(++pos==int(b.size()))pos=0;
 }
 // Only used after silent() has established the whole ring is quiet.
 void advanceQuiet() noexcept{b[pos]=0;if(++pos==int(b.size()))pos=0;}
 double interpolated(double samples)const{return fractionalTap(b,pos,samples);}
 // Centred 20-point Lagrange return tap keeps half-sample stereo
 // repeats balanced even when the wet path is full bandwidth.
 double lastFraction=-1,weights[20]{};
 double returnTap(double samples){
  if(samples<10||samples>double(b.size()-11))return interpolated(samples);
  int whole=int(samples),n=int(b.size()),base=pos-whole;
  if(base<0)base+=n;
  double f=samples-whole;
  if(f==0)return b[base];
  if(f!=lastFraction){
   lastFraction=f;
   // Start at the nearest node to avoid dividing by a tiny distance.
   int pivot=f<.5?0:1;
   double w=1;
   for(int m=-9;m<=10;m++)if(m!=pivot)w*=(f-m)/double(pivot-m);
   weights[pivot+9]=w;
   for(int j=pivot;j<10;j++)
    weights[j+10]=-weights[j+9]*(10-j)*(f-j)/((j+10)*(f-j-1));
   for(int j=pivot;j> -9;j--)
    weights[j+8]=-weights[j+9]*(j+9)*(f-j)/((11-j)*(f-j+1));
  }
  double value=0;
  // Most taps do not cross the circular boundary. Keep the exact
  // accumulation order while eliminating per-tap wrap tests there.
  if(base>=10&&base+9<n){
   const float* samples=b.data()+base+9;
   for(int j=0;j<20;++j)value+=weights[j]*samples[-j];
  }else for(int j=-9;j<=10;j++){
   double w=weights[j+9];
   int index=base-j;if(index<0)index+=n;if(index>=n)index-=n;
   value+=w*b[index];
  }
  return value;
 }
 double read(double samples)const{
  double t=pos-clip(samples,1,double(b.size()-3));if(t<0)t+=b.size();int i=int(t),j=i+1==int(b.size())?0:i+1;return b[i]+(t-i)*(b[j]-b[i]);
 }
};
struct TimeFX{
 BlendPower power;ReturnEQ eq;
 double jetBass[2]{},jetDC[2]{},jetTop[2]{},jetMs[2]{},jetBassK=0,jetTopK=0,jetSlew=0;
 double fast=0,slow=0,inPower=0,outPower=0,match=1;
 double duckEnvelope=0,duckAttack=0,duckRelease=0,feedbackLow[2]{},feedbackHigh[2]{};
 double feedbackCut[2]{-1,-1},feedbackPole[2]{};
 double fastK=0,slowK=0,avgK=0,trimK=0,lowK=0,highK=0;
 Ring lines[12],scatter[8];double sr=48000,bpm=120,bar=4,ppq=0,phase=0,gate=1,feedback[2]{},lp[12]{},hp[2]{},ap[2][8]{},env[2]{},time[2]{},diff[8]{};
 bool fresh=true;int kind=0;
 void prepare(int k,double rate){
  *this=TimeFX{};kind=k;sr=rate;power.prepare(sr);power.perceptual(sr);if(k==11||k==12)power.fastTracking(sr);eq.prepare(sr);
  jetBassK=-std::expm1(-2*pi*145/sr);jetTopK=-std::expm1(-2*pi*std::min(12500.,sr*.38)/sr);jetSlew=-std::expm1(-1/(.003*sr));
  fastK=-std::expm1(-1/(.002*sr));slowK=-std::expm1(-1/(.080*sr));
  avgK=-std::expm1(-1/(.32*sr));trimK=-std::expm1(-1/(.035*sr));
  lowK=-std::expm1(-2*pi*180/sr);highK=-std::expm1(-2*pi*3400/sr);
  if(k==9||k==12)for(int j=0;j<2;j++)lines[j].init(int(sr*(k==9?8.01:.04)),k==9);
  if(k==9||k==10){
   duckAttack=-std::expm1(-1/(.008*sr));duckRelease=-std::expm1(-1/(.16*sr));
  }
  if(k==9){scatter[0].init(int(sr*.007),true);scatter[1].init(int(sr*.011),true);}
  if(k==10){for(auto& d:lines)d.init(int(sr*.55),true);for(auto& d:scatter)d.init(int(sr*.03),true);}
 }
 double pole(double x,double& z,double hz){z+=(1-std::exp(-2*pi*std::min(.475*sr,hz)/sr))*(x-z);return z;}
 double tone(int c,double x,double low,double high){return pole(x-pole(x,hp[c],low),lp[8+c],high);}
 void mix(double* x,double l,double r,double width,double wet){
  double m=(l+r)*.5,s=(l-r)*.005*width;power.apply(x,m+s,m-s,.01*wet);}
 // Both channels share the tone controls. Recompute only when a cutoff
 // changes, including every step of its existing automation smoothing.
 double echoCut[2]{-1,-1},echoPole[2]{},echoSlew=0;
 double duckGain(const double* x,double amount){
  if(amount<=0){duckEnvelope=0;return 1;}
  const double level=std::max(std::abs(x[0]),std::abs(x[1]));
  duckEnvelope+=(level>duckEnvelope?duckAttack:duckRelease)*(level-duckEnvelope);
  return 1-.0095*amount*clip((duckEnvelope-.015)*5);
 }
 // Keep EQ tails, gain tracking and automation running even while the
 // delay network sleeps. The input itself remains present in the dry mix.
 bool echoNetworkQuiet(const double* x) const noexcept{
  if(!Ring::quiet(x[0])||!Ring::quiet(x[1]))return false;
  for(int c=0;c<2;++c)if(!lines[c].silent()||!scatter[c].silent()||
    !Ring::quiet(hp[c])||!Ring::quiet(lp[8+c])||
    !Ring::quiet(feedbackLow[c])||!Ring::quiet(feedbackHigh[c]))return false;
  return true;
 }
 bool reverbNetworkQuiet(const double* x) const noexcept{
  if(!Ring::quiet(x[0])||!Ring::quiet(x[1]))return false;
  for(int j=0;j<10;++j)if(!lines[j].silent()||!Ring::quiet(lp[j]))return false;
  for(int j=0;j<8;++j)if(!scatter[j].silent())return false;
  return Ring::quiet(hp[0])&&Ring::quiet(hp[1]);
 }
 void echoReturn(double* x,double l,double r,const V& p){
  eq.shape(p[16],p[17],p[18],p[19],p[20],p[21],p[22]);eq.set(p[13],p[14],p[15]);eq.tick(l,r);
  const double duck=duckGain(x,p[24]);mix(x,l*duck,r*duck,p[10],p[11]);
 }
 void echo(double* x,const V& p){
  if(echoSlew==0)echoSlew=-std::expm1(-1/(sr*.04));
  for(int i=0;i<2;i++)if(echoCut[i]!=p[8+i]){
   echoCut[i]=p[8+i];echoPole[i]=1-std::exp(-2*pi*std::min(.475*sr,echoCut[i])/sr);
  }
  for(int c=0;c<2;++c){
   double target=sr*(p[4+c]?60/bpm*beats(int(p[4+c])):p[2+c]*.001);
   time[c]=fresh?target:time[c]+(target-time[c])*echoSlew;
  }
  const bool diffuse=p[23]>.5;
  if(echoNetworkQuiet(x)){
   for(int c=0;c<2;++c){
    lines[c].advanceQuiet();
    if(diffuse&&(!p[7]||c==0))scatter[c].advanceQuiet();
    hp[c]=lp[8+c]=feedbackLow[c]=feedbackHigh[c]=0;
   }
   echoReturn(x,0,0,p);return;
  }
  double y[2];for(int c=0;c<2;c++){
   double tap=(p[7]&&c==1)?lines[c].returnTap(time[c]):lines[c].interpolated(time[c]);
   hp[c]+=echoPole[0]*(tap-hp[c]);
   double filtered=tap-(p[8]>20?hp[c]:0);lp[8+c]+=echoPole[1]*(filtered-lp[8+c]);
   y[c]=(p[7]&&c==1)?tap:(p[9]<20000?lp[8+c]:filtered);}
  if(diffuse)for(int i=0;i<2;++i)if(feedbackCut[i]!=p[18+i]){
   feedbackCut[i]=p[18+i];feedbackPole[i]=-std::expm1(-2*pi*std::min(.475*sr,feedbackCut[i])/sr);
  }
  for(int c=0;c<2;c++){
   double send=p[7]?(c?0:.5*(x[0]+x[1])):x[c];
   double a=y[p[7]?1-c:c];double sat=(p[7]&&c==1)?0:p[12]*.01;
   // A complete L/R pair is one repeat. Preserve the original round-trip
   // decay and keep the first right echo independent of Feedback.
   double fb=.01*p[6],feed=p[7]?(c?1.:fb*fb):fb;
   // The first stereo pair stays clear. Soften the signal that recirculates.
   if(diffuse&&(!p[7]||c==0)){
    feedbackLow[c]+=feedbackPole[0]*(a-feedbackLow[c]);
    if(p[18]>20)a-=feedbackLow[c];
    feedbackHigh[c]+=feedbackPole[1]*(a-feedbackHigh[c]);
    if(p[19]<20000)a=feedbackHigh[c];
    const double amount=p[25]*.01;
    const double gain=.62*amount;
    const double scattered=scatter[c].read(sr*(c?.0091:.0059))-gain*a;
    scatter[c].put(a+gain*scattered);
    a+=amount*(scattered-a);
   }
   lines[c].put(send+feed*(sat==0?a:(1-sat)*a+sat*std::tanh(a)));}
  echoReturn(x,y[0],y[1],p);
 }
 // Cache only coefficients, never signal or modulation. Refresh immediately
 // when a smoothed control changes. Both loop delays contribute to decay.
 double roomKey[6]{},lengthMs[8]{},scatterSamples[8]{},loopGain[8]{},scatterGain[8]{},roomPole[3]{};
 void reverbReturn(double* x,double l,double r,const V& p){
  eq.shape(p[18],p[19],p[20],p[21],p[22],p[23],p[24]);eq.set(p[15],p[16],p[17]);eq.tick(l,r);
  const double extra=std::max(0.,p[10]-110.);
  const double width=std::min(p[10],110.)+extra/(1.+extra/22.);
  const double duck=duckGain(x,p[25]);
  mix(x,l*duck,r*duck,width,p[14]);phase+=p[9]/sr;
 }
 void reverb(double* x,const V& p){
  if(reverbNetworkQuiet(x)){
   // All input, feedback and diffusion histories are quiet. Do not reset
   // ring positions or phase, and never truncate any significant tail.
   for(int j=0;j<10;++j){lines[j].advanceQuiet();lp[j]=0;}
   for(int j=0;j<8;++j)scatter[j].advanceQuiet();
   hp[0]=hp[1]=0;reverbReturn(x,0,0,p);return;
  }
  const double ms[]={29.7,34.3,39.1,43.7,48.1,53.3,59.9,67.1};
  double y[8],sum=0,early[2],input[2];bool plate=p[2]==1;const double modulation=p[2]==2?1.65:1.;
  for(int c=0;c<2;c++){auto& d=lines[8+c];d.put(x[c]);input[c]=d.read(1+sr*p[3]*.001);
   early[c]=.56*d.read(1+sr*(p[3]+(c?13:9))*.001)-.35*d.read(1+sr*(p[3]+(c?23:31))*.001);}
  // Ease the shortest Plate paths away from sparse, strongly pitched modes.
  // The curve meets the original size mapping smoothly at 45%.
  double small=plate?std::max(0.,1.-p[5]/45.):0.;
  double size=(.35+.011*(p[5]+18*small*small))*(plate?.62:1.);
  const double key[]={size,p[4],p[2],p[7],p[12],p[13]};
  if(!std::equal(key,key+6,roomKey)){
   std::copy(key,key+6,roomKey);
   for(int j=0;j<8;j++){
    lengthMs[j]=ms[j]*size;
    double seconds=(.0023+.00071*j)*(plate?.75:1.);
    scatterSamples[j]=sr*seconds;
    loopGain[j]=std::pow(.001,lengthMs[j]/(1000*p[4]));
    scatterGain[j]=std::pow(.001,seconds/p[4]);
   }
   for(int j=0;j<3;j++)roomPole[j]=1-std::exp(-2*pi*std::min(.475*sr,key[3+j])/sr);
  }
  for(int j=0;j<8;j++){
   double length=lengthMs[j];
   double tap=sr*.001*(length+.018*(1+small)*modulation*p[8]*std::sin(2*pi*phase*(1+.037*j)+j));
   lp[j]+=roomPole[0]*(lines[j].read(tap)-lp[j]);y[j]=lp[j];sum+=y[j];}
  for(int j=0;j<8;j++){
   // Attenuate the delayed diffusion path inside its feedback loop.
   double rt=loopGain[j];
   double send=.24*(input[j&1]+.35*early[j&1])*(j%3?1:-1);
   double a=send+(y[j]-.25*sum)*rt;
   double g=.0074*p[6],z=scatterGain[j]*scatter[j].read(scatterSamples[j])-g*a;scatter[j].put(a+g*z);lines[j].put(z);}
  double l=.48*(y[0]+y[2]-y[5]+y[7]),r=.48*(y[1]+y[3]-y[4]+y[6]);
  auto finish=[&](int c,double sample){
   double v=sample+early[c]*p[11]*.01;
   hp[c]+=roomPole[1]*(v-hp[c]);v-=p[12]>20?hp[c]:0;lp[8+c]+=roomPole[2]*(v-lp[8+c]);return p[13]<20000?lp[8+c]:v;
  };
  l=finish(0,l);r=finish(1,r);reverbReturn(x,l,r,p);
 }
 void flange(double* x,const V& p){
  // Sweep in octaves so comb notches move evenly through the lead register.
  // Keep the low band out of the feedback loop and out of wet gain matching.
  double high[2],wet[2];
  for(int c=0;c<2;c++){
   double t=cycle(phase+c*p[7]/360);
   double wave=p[8]?1-4*std::abs(t-.5):std::sin(2*pi*t);
   double target=clip(p[4]*std::exp2(wave*.036*p[3]),.075,30);
   jetMs[c]+=fresh?target-jetMs[c]:jetSlew*(target-jetMs[c]);
   jetBass[c]+=jetBassK*(x[c]-jetBass[c]);high[c]=x[c]-jetBass[c];
   double tap=lines[c].interpolated(sr*.001*jetMs[c]);
   jetDC[c]+=jetBassK*(tap-jetDC[c]);
   jetTop[c]+=jetTopK*(tap-jetDC[c]-jetTop[c]);
   double loop=std::tanh(.85*jetTop[c])/.85;
   lines[c].put(high[c]+p[5]*.01*loop);
   wet[c]=tap;
  }
  double amount=p[6]*.01;
  power.apply(high,wet[0],wet[1],amount);
  if(amount>0)for(int c=0;c<2;c++)x[c]=jetBass[c]+high[c];
  int sync=int(p[9]);
  double duration=sync>=13?std::max(.25,bar)*(1<<std::clamp(sync-12,1,3)):beats(sync);
  phase=cycle(phase+(sync?bpm/(60*duration):p[2])/sr);
 }
 void motion(double* x,const V& p){
  if(kind==12){flange(x,p);return;}
  double y[2];for(int c=0;c<2;c++){
   double t=cycle(phase+c*p[7]/360),wave=p[8]?1-4*std::abs(t-.5):std::sin(2*pi*t);
   double a=x[c]+feedback[c]*p[5]*.01;
   double f=clip(p[4]*std::exp2(wave*p[3]*.035),25,.43*sr),g=std::tan(pi*f/sr),k=(g-1)/(g+1);
   for(int j=0;j<6;j++){double b=k*a+ap[c][j];ap[c][j]=a-k*b;a=b;}y[c]=a;
   feedback[c]=std::tanh(y[c]);}
  mix(x,y[0],y[1],100,p[6]);
  const int sync=int(p[9]);
  const double duration=sync>=13?std::max(.25,bar)*(1<<std::clamp(sync-12,1,5)):beats(sync);
  phase=cycle(phase+(sync?bpm/(60*duration):p[2])/sr);
 }
 void enhance(double* x,const V& p){
  int mode=int(p[2]);double amount=clip(p[3]*.01);
  double peak=std::max(std::abs(x[0]),std::abs(x[1]));
  fast+=fastK*(peak-fast);slow+=slowK*(peak-slow);
  double hit=clip((fast-slow)/(slow+.015),-.55,1.4);
  double wet[2];
  for(int c=0;c<2;c++){
   lp[c]+=lowK*(x[c]-lp[c]);lp[c+2]+=highK*(x[c]-lp[c+2]);
   double lo=lp[c],hi=x[c]-lp[c+2],mid=x[c]-lo-hi;
   switch(mode){
    case 0: // Bass harmonics survive small speakers.
     wet[c]=.63*std::tanh(6*lo)+.42*lo+.92*mid+.72*hi;break;
    case 1: // Linked attack emphasis followed by a quieter sustain.
     wet[c]=std::tanh((1+1.35*hit)*(1.65*lo+1.25*mid+1.85*hi));break;
    case 2: // Excite the upper band and soften the largest sibilant peaks.
     wet[c]=.78*lo+mid+.51*std::tanh(8*hi+.12)-.51*std::tanh(.12);break;
    default: // Linked compression feeding a dense soft knee.
     wet[c]=std::tanh(5.2*(lo+1.12*mid+.84*hi)/std::sqrt(1+10*slow));break;
   }
  }
  // Match the processed endpoint before blending. Keep a shared stereo gain
  // and hold it in silence. Amount zero always passes the original samples.
  inPower+=avgK*(x[0]*x[0]+x[1]*x[1]-inPower);
  outPower+=avgK*(wet[0]*wet[0]+wet[1]*wet[1]-outPower);
  if(inPower>1e-10&&outPower>1e-10){
   double target=clip(std::sqrt(inPower/outPower),.18,2.);
   match+=(fresh?1.:trimK)*(target-match);
  }
  power.apply(x,match*wet[0],match*wet[1],amount*(1.55-.55*amount));
 }
 double gateKey[5]{-1,-1,-1,-1,-1},gateDuration=4,gateSlew=0,gateBassPole=0;
 void rhythm(double* x,const V& p){
  if(gateKey[0]!=bar||gateKey[1]!=p[3]||gateKey[2]!=p[4]){
   gateKey[0]=bar;gateKey[1]=p[3];gateKey[2]=p[4];
   gateDuration=bar*std::exp2(p[3]-2)*(p[4]==1?1.5:p[4]==2?2./3:1);
  }
  if(gateKey[3]!=p[7]){gateKey[3]=p[7];gateSlew=-std::expm1(-1/(sr*.001*p[7]));}
  if(gateKey[4]!=p[8]){gateKey[4]=p[8];gateBassPole=1-std::exp(-2*pi*std::min(.475*sr,p[8])/sr);}
  phase=cycle(ppq/gateDuration);double target=1-(1-gateShape(p,phase))*.01*p[6];
  gate+=gateSlew*(target-gate);
  for(int c=0;c<2;c++){double bass=0;if(p[8]>20){lp[c]+=gateBassPole*(x[c]-lp[c]);bass=lp[c];}x[c]+=(x[c]-bass)*(gate-1)*p[9]*.01;}
 }
 void process(double* x,const V& p){
  switch(kind){case 9:echo(x,p);break;case 10:reverb(x,p);break;case 11:case 12:motion(x,p);break;case 13:enhance(x,p);break;case 14:rhythm(x,p);break;}
  ppq+=bpm/(60*sr);fresh=false;
 }
};
