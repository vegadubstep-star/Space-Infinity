// Optional independent VST3 host render. No audio device or editor is used.
#if defined(__linux__)
#include <time.h>
static double threadUs(){
 timespec t{};
 if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))return -1;
 return double(t.tv_sec)*1e6+t.tv_nsec*.001;
}
#endif
struct TestClock:AudioPlayHead{
 int64 samples=0;
 Optional<PositionInfo> getPosition()const override{
  PositionInfo p;p.setIsPlaying(true);p.setBpm(165.);p.setTimeInSamples(samples);
  p.setPpqPosition(samples*165./(60*48000));return p;
 }
};
static int soak(AudioPluginInstance& plugin,int single=-1){
 TestClock clock;plugin.setPlayHead(&clock);
 XmlElement rack("SpaceStack");rack.setAttribute("schema",3);rack.setAttribute("quality",2);
 auto* chain=rack.createNewChildElement("Chain");
 for(int k=0;k<15;k++){if(single!=-1 && single!=k)continue;auto* item=chain->createNewChildElement("Slot");item->setAttribute("id",k);item->setAttribute("type",k);}
 MemoryBlock payload;AudioProcessor::copyXmlToBinary(rack,payload);
 XmlElement wrapper("VST3PluginState");wrapper.createNewChildElement("IComponent")->addTextElement(payload.toBase64Encoding());
 MemoryBlock state;AudioProcessor::copyXmlToBinary(wrapper,state);plugin.setStateInformation(state.getData(),int(state.getSize()));
 plugin.prepareToPlay(48000,512);
 if(single==-1 && plugin.getLatencySamples()!=191)return 30;
 AudioBuffer<float> storage(2,512);MidiBuffer midi;double total=0;uint64 hash=14695981039346656037ULL;
 for(int size:{64,128,256,512}){
  if(single!=-1 && size!=64)break;
  int duration=(single==-1?30:6)*48000;
  #if defined(__linux__)
  int cpuMiss=0;double maxCpu=0;
  #endif
  std::vector<double> costs;int missed=0;double peak=0,energy=0;
  for(int n=0;n<duration;n+=size){
   int count=std::min(size,duration-n);AudioBuffer<float> b(storage.getArrayOfWritePointers(),2,count);
   for(int i=0;i<count;i++){
    double t=(clock.samples+i)/48000.,beat=std::fmod(t*165./60.,1.);
    double kick=.18*std::exp(-13*beat)*std::sin(6.28318530718*(52*t+2*(1-std::exp(-50*beat))));
    double bass=.09*std::sin(6.28318530718*55*t)*std::pow(std::sin(3.14159265359*beat),2);
    for(int c=0;c<2;c++){
     double lead=0;for(int j=1;j<=9;j++)lead+=.05*std::sin(6.28318530718*(c?220.6:219.4)*j*t)/j;
     b.setSample(c,i,float(kick+bass+lead));
    }
   }
   #if defined(__linux__)
   double before=threadUs();
   #endif
   auto start=std::chrono::steady_clock::now();plugin.processBlock(b,midi);
   double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
   #if defined(__linux__)
   double after=threadUs();
   if(before<0||after<before)return 33;
   if(count==size){maxCpu=std::max(maxCpu,after-before);cpuMiss+=after-before>count*1e6/48000.;}
   #endif
   if(count==size){costs.push_back(us);missed+=us>count*1e6/48000.;}
   for(int c=0;c<2;c++)for(int i=0;i<count;i++){
    double v=b.getSample(c,i);if(!std::isfinite(v))return 31;
    uint64 bits;std::memcpy(&bits,&v,sizeof(bits));hash=(hash^bits)*1099511628211ULL;
    peak=std::max(peak,std::abs(v));energy+=v*v;
   }
   clock.samples+=count;
  }
  if(energy<1e-6)return 32;
  std::sort(costs.begin(),costs.end());total+=energy;
  #if defined(__linux__)
  std::cout<<"thread_max_us "<<maxCpu<<" thread_over_budget "<<cpuMiss<<std::endl;
  #endif
  std::cout<<"slot "<<single<<" frames "<<size<<" calls "<<costs.size()<<" median_us "<<costs[costs.size()/2]<<" p99_us "<<costs[size_t(.99*costs.size())]<<" max_us "<<costs.back()<<" over_budget "<<missed<<" peak "<<peak<<" hash "<<hash<<std::endl;
 }
 plugin.releaseResources();plugin.setPlayHead(nullptr);return total>0?0:33;
}
