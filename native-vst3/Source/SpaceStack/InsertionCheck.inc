// Exercise actual rack publication while a stereo signal is already flowing.
static int insertionCheck(){
 auto rack=std::make_unique<Rack>();auto& r=*rack;MidiBuffer midi;
 for(int rate:{44100,48000,96000})for(int block:{32,127}){
  AudioBuffer<float> b(2,block);
  for(int k=0;k<15;k++){
   r.prepareToPlay(rate,block);
   double minRatio=100,in=0,out=0,worst=0;int window=0;
   int lead=(rate/8/block)*block;
   for(int n=-lead;n<rate;n+=block){
    if(n==0)r.add(k);
    auto sample=[&](int i,int c){return float(.12*std::sin(2*fx5::pi*(n+i)*(c?701:431)/rate)+.08*std::sin(2*fx5::pi*(n+i)*131/rate));};
    for(int c=0;c<2;c++)for(int i=0;i<block;i++)b.setSample(c,i,sample(i,c));
    r.processBlock(b,midi);
    if(n<0)continue;
    for(int i=0;i<block;i++){
     for(int c=0;c<2;c++){
      double y=b.getSample(c,i),x=sample(i,c);
      checkAudit(std::isfinite(y),"insert finite");
      worst=std::max(worst,std::abs(y-x));in+=x*x;out+=y*y;
      if(n+i==0)checkAudit(std::abs(x-y)<1e-6,"first live insert sample");
      if(k==9&&n+i<rate*.24)checkAudit(std::abs(x-y)<1e-6,"live input before first echo");
     }
     if(++window==rate/100){
      if(n+i<rate*.025)minRatio=std::min(minRatio,out/in);
      in=out=0;window=0;
     }
    }
   }
   if(k==5||k==6)checkAudit(worst<1e-6,"neutral live insert null");
   checkAudit(!r.slots[0]->insertion.active,"insert finished");
   std::cout<<rate<<" "<<block<<" "<<k<<" initial 10ms minimum dB "<<10*std::log10(minRatio)<<std::endl;
   checkAudit(minRatio>.89,"live insertion dropout");
   r.remove(0);
  }
 }
 // Master dry must also stay live while a new latency tap fills.
 for(int k:{0,2,3}){
  r.prepareToPlay(48000,32);r.state.getParameter("Wet")->setValueNotifyingHost(0);
  AudioBuffer<float> b(2,32);auto tone=[](int t){return float(.2*std::cos(.024*t));};
  for(int n=-4096;n<4096;n+=32){
   if(n==0)r.add(k);
   for(int c=0;c<2;c++)for(int i=0;i<32;i++)b.setSample(c,i,tone(n+i));
   r.processBlock(b,midi);
   int lag=r.getLatencySamples();
   for(int i=0;i<32;i++){
    int t=n+i;
    if(t<lag)checkAudit(std::abs(b.getSample(0,i)-tone(t))<1e-6,"master dry fill");
    if(t>lag+64)checkAudit(std::abs(b.getSample(0,i)-tone(t-lag))<1e-6,"master dry aligned");
   }
  }
  r.remove(0);
 }
 r.state.getParameter("Wet")->setValueNotifyingHost(1);
 // Adding a neutral EQ behind an active delay must leave its tail intact.
 auto control=std::make_unique<Rack>();
 for(auto* q:{&r,control.get()}){q->add(9);q->prepareToPlay(48000,64);}
 AudioBuffer<float> a(2,64),b(2,64);
 for(int n=0;n<48000;n+=64){
  if(n==16384)r.add(6);
  for(int c=0;c<2;c++)for(int i=0;i<64;i++){
   float x=.16f*std::sin(.036*(n+i));a.setSample(c,i,x);b.setSample(c,i,x);
  }
  r.processBlock(a,midi);control->processBlock(b,midi);
  for(int c=0;c<2;c++)for(int i=0;i<64;i++)checkAudit(std::abs(a.getSample(c,i)-b.getSample(c,i))<1e-6,"existing chain continuity");
 }
 std::cout<<"Live insertion and existing echo continuity passed"<<std::endl;return 0;
}
