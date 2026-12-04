#include <fstream>
// Optional developer render from the original 48 kHz stereo probe.
static int listenCheck(){
 std::ifstream input("dry.raw",std::ios::binary);
 std::vector<float> src(1920000);
 if(!input.read(reinterpret_cast<char*>(src.data()),src.size()*sizeof(float)))return 55;
 auto r=std::make_unique<Rack>();MidiBuffer midi;AudioBuffer<float> audio(2,128);
 auto set=[&](String id,float v){auto* p=r->state.getParameter(id);if(!p)throw std::runtime_error(id.toStdString());p->setValueNotifyingHost(p->convertTo0to1(v));};
 for(int k:{3,13})for(int mode=0;mode<(k==3?13:4);mode++){
  r->add(k);if(k==3)set("S1_fx3p8",100);set("S1_"+fx5::key(k,2),mode);set("S1_"+fx5::key(k,k==3?7:3),k==3?55:90);
  r->prepareToPlay(48000,128);int lag=r->getLatencySamples();
  std::ofstream file(std::to_string(k)+"-"+std::to_string(mode)+".raw",std::ios::binary);
  for(int n=0;n<960000+lag;n+=128){
   for(int i=0;i<128;i++)for(int c=0;c<2;c++)audio.setSample(c,i,n+i<960000?src[2*(n+i)+c]:0);
   r->processBlock(audio,midi);
   for(int i=0;i<128;i++)if(n+i>=lag&&n+i<960000+lag)for(int c=0;c<2;c++){
    float v=audio.getSample(c,i);if(!std::isfinite(v)||!file.write(reinterpret_cast<char*>(&v),4))return 56;
   }
  }
  r->remove(0);
 }
 r->add(12);r->prepareToPlay(48000,128);
 struct Tempo:AudioPlayHead{
  Optional<PositionInfo> getPosition()const override{PositionInfo p;p.setBpm(165.);p.setIsPlaying(true);return p;}
 } tempo;
 r->setPlayHead(&tempo);
 std::ofstream flange("flange.raw",std::ios::binary);
 for(int n=0;n<960000;n+=128){
  for(int i=0;i<128;i++)for(int c=0;c<2;c++)audio.setSample(c,i,src[2*(n+i)+c]);
  r->processBlock(audio,midi);
  for(int i=0;i<128;i++)for(int c=0;c<2;c++){float v=audio.getSample(c,i);flange.write(reinterpret_cast<char*>(&v),4);}
 }
 r->remove(0);
 for(int j=0;j<5;j++){
  r->add(14);auto& preset=fx5::gates[j];
  auto gateSet=[&](int i,double v){set("S1_"+fx5::key(14,i),float(v));};
  gateSet(2,20);gateSet(3,2);gateSet(4,0);gateSet(5,preset.curve);gateSet(6,preset.depth);gateSet(7,preset.smooth);
  for(int i=0;i<64;i++)gateSet(10+i,fx5::gateLevel(j,i));
  r->prepareToPlay(48000,128);
  std::ofstream file("gate"+std::to_string(j)+".raw",std::ios::binary);
  for(int n=0;n<384000;n+=128){
   for(int i=0;i<128;i++)for(int c=0;c<2;c++)audio.setSample(c,i,src[2*(n+i)+c]);
   r->processBlock(audio,midi);
   for(int i=0;i<128;i++)for(int c=0;c<2;c++){float x=audio.getSample(c,i);file.write(reinterpret_cast<char*>(&x),4);}
  }
  r->remove(0);
 }
 r->setPlayHead(nullptr);
 r->add(9);set("S1_fx9p7",1);set("S1_fx9p6",0);set("S1_fx9p11",100);
 set("S1_fx9p4",0);set("S1_fx9p5",0);set("S1_fx9p2",250);set("S1_fx9p3",375);
 r->prepareToPlay(48000,128);
 std::ofstream ping("ping.raw",std::ios::binary);
 for(int n=0;n<192000;n+=128){
  for(int i=0;i<128;i++){
   double t=((n+i)%96000)/48000.;
   float x=t<.16?.4*std::sin(2*fx5::pi*440*t)*std::exp(-34*t):0;
   audio.setSample(0,i,x);audio.setSample(1,i,x);
  }
  r->processBlock(audio,midi);
  for(int i=0;i<128;i++)for(int c=0;c<2;c++){float v=audio.getSample(c,i);ping.write(reinterpret_cast<char*>(&v),4);}
 }
 r->remove(0);
 std::ofstream levels("levels.raw",std::ios::binary);int distortionIndex=0;
 for(auto item:std::vector<std::pair<int,String>>{{1,"mix"},{2,"blend"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{3,"fx3p8"},{4,"fx4p6"},{9,"fx9p11"},{10,"fx10p14"},{11,"fx11p6"},{12,"fx12p6"},{3,"Wet"}}){
  r->add(item.first);if(item.first==3){set("S1_fx3p2",item.second=="Wet"?0:distortionIndex++);set("S1_fx3p7",55);set("S1_fx3p8",100);}r->prepareToPlay(48000,128);
  std::cout<<item.second;
  for(int wet:{100,75,50,25,0}){
   set(item.second=="Wet"?"Wet":"S1_"+item.second,float(wet));double in=0,out=0;
   for(int n=0;n<48000*5;n+=128){
    for(int i=0;i<128;i++)for(int c=0;c<2;c++){
     float v=src[2*(300000+(n+i)%48000)+c];audio.setSample(c,i,v);
     if(n>=48000*4)in+=v*v;
    }
    r->processBlock(audio,midi);
    if(n>=48000*4)for(int i=0;i<128;i++)for(int c=0;c<2;c++){double v=audio.getSample(c,i);out+=v*v;float sample=float(v);levels.write(reinterpret_cast<char*>(&sample),4);}
   }
   std::cout<<" "<<10*std::log10(out/in);
  }
  std::cout<<std::endl;r->remove(0);
 }
 return 0;
}
