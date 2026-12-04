// Four separate serial track inserts. Exclude source generation from callback timing.
#include <thread>
template<class Make> int sessionCheck(Make make,bool paced=false){
 TestClock clock;
 std::unique_ptr<AudioPluginInstance> fx[4];
 const std::vector<int> chains[]={{6,3,8},{0,5,7},{4,1,9,10},{11,12,14,2,13}};
 AudioBuffer<float> tracks[4];MidiBuffer midi;
 for(int k=0;k<4;k++){
  fx[k]=make();fx[k]->setPlayHead(&clock);
  XmlElement rack("SpaceStack");rack.setAttribute("schema",3);rack.setAttribute("quality",2);
  auto* chain=rack.createNewChildElement("Chain");
  for(int type:chains[k]){
   auto* slot=chain->createNewChildElement("Slot");
   slot->setAttribute("id",type);slot->setAttribute("type",type);
   if(type==3)for(int i:{7,8}){
    auto* value=rack.createNewChildElement("PARAM");value->setAttribute("id","S4_fx3p"+String(i));value->setAttribute("value",i==7?55:100);
   }
   if(type==1||type==2||type==3||type==4||(type>=9&&type<=12)){
    auto* value=rack.createNewChildElement("PARAM");value->setAttribute("id","S"+String(type+1)+"_matchGain");value->setAttribute("value",1);
   }
  }
  MemoryBlock data,state;AudioProcessor::copyXmlToBinary(rack,data);
  XmlElement wrapper("VST3PluginState");wrapper.createNewChildElement("IComponent")->addTextElement(data.toBase64Encoding());
  AudioProcessor::copyXmlToBinary(wrapper,state);fx[k]->setStateInformation(state.getData(),int(state.getSize()));
  fx[k]->prepareToPlay(48000,512);
  if(fx[k]->getLatencySamples()!=std::array<int,4>{32,31,0,128}[k])return 41;
 }
 for(int size:{32,64,128,256,512}){
  if(!paced&&size==32)continue;
  for(auto& b:tracks)b.setSize(2,size);
  std::vector<double> times;double energy[4]{};int misses=0;
  times.reserve(48000*24/size);
  using Clock=std::chrono::steady_clock;
  auto epoch=Clock::now()+std::chrono::milliseconds(10);
  auto due=[&](int sample){return epoch+std::chrono::nanoseconds(1000000000LL*sample/48000);};
  int lateStart=0,lateFinish=0;
  for(int n=0;n<48000*24;n+=size){
   for(int i=0;i<size;i++){
    double t=(clock.samples+i)/48000.,beat=t*165/60,b=std::fmod(beat,1.);
    double f=std::array<double,4>{220,261.6256,329.6276,293.6648}[int(beat/4)%4];
    bool playing=int(beat)%32<28;
    for(int c=0;c<2;c++){
     double lead=0;for(int j=1;j<=12;j++)lead+=std::sin(6.28318530718*(f+c*.6)*j*t)/j;
     double v[]={.28*std::exp(-16*b)*std::sin(6.28318530718*(52*t+2*(1-std::exp(-50*b)))),
      .18*std::sin(6.28318530718*f*.25*t)*std::pow(std::sin(3.14159265359*b),4),
      .11*lead*std::exp(-3*std::fmod(beat*2,1.)),.06*std::sin(6.28318530718*(f*.5+c*.3)*t)};
     for(int k=0;k<4;k++)tracks[k].setSample(c,i,playing?float(v[k]):0.f);
    }
   }
   if(paced){
    std::this_thread::sleep_until(due(n)-std::chrono::microseconds(150));
    while(Clock::now()<due(n)){}
   }
   auto start=Clock::now();
   for(int k=0;k<4;k++)fx[k]->processBlock(tracks[k],midi);
   auto finish=Clock::now();
   if(paced){lateStart+=start>=due(n+size);lateFinish+=finish>due(n+size);}
   double us=std::chrono::duration<double,std::micro>(finish-start).count();
   times.push_back(us);misses+=us>size*1e6/48000.;
   for(int k=0;k<4;k++)for(int c=0;c<2;c++)for(int i=0;i<size;i++){
    double x=tracks[k].getSample(c,i);if(!std::isfinite(x))return 42;energy[k]+=x*x;
   }
   clock.samples+=size;
  }
  for(double e:energy)if(e<1e-5)return 43;
  if(paced)std::cout<<"already_late "<<lateStart<<" finished_late "<<lateFinish<<" ";
  std::sort(times.begin(),times.end());
  std::cout<<size<<" calls "<<times.size()<<" median_us "<<times[times.size()/2]<<" p99_us "<<times[times.size()*99/100]<<" missed "<<misses<<std::endl;
 }
 for(auto& p:fx){p->releaseResources();p->setPlayHead(nullptr);}
 return 0;
}
