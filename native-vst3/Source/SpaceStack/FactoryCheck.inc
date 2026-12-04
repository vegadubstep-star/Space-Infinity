static int factoryCheck(){
 struct Clock:AudioPlayHead{double bpm=165;int n=0;
 Optional<PositionInfo> getPosition()const override{PositionInfo p;p.setBpm(bpm);p.setIsPlaying(true);p.setTimeInSamples(n);p.setPpqPosition(n*bpm/(48000.*60));return p;}
 }clock;
 auto r=std::make_unique<Rack>();r->setPlayHead(&clock);r->prepareToPlay(48000,128);
 MidiBuffer midi;AudioBuffer<float> b(2,128);
 for(int j=0;j<12;j++){
  std::cout<<"Loading "<<j<<std::endl;
  if(!r->loadFactory(j))return 61;
  auto path=File::getCurrentWorkingDirectory().getChildFile(Rack::factoryNames()[j].upToFirstOccurrenceOf("   /",false,false).trim().replace("   ","-")+".stack");
  if(!r->saveFile(path)||!r->loadFile(path))return 62;
  for(int bpm:{138,165}){
   if(!r->loadFactory(j))return 63;
   clock.bpm=bpm;auto base=std::to_string(j)+"-"+std::to_string(bpm);
   std::ifstream in(base+".in",std::ios::binary);std::ofstream out(base+".out",std::ios::binary);
   if(!in||!out)return 64;
   int lag=r->getLatencySamples();float data[256];
   for(clock.n=0;clock.n<48000*11+lag;clock.n+=128){
    std::fill_n(data,256,0.f);in.read((char*)data,sizeof(data));
    for(int i=0;i<256;i++)b.setSample(i%2,i/2,data[i]);
    r->processBlock(b,midi);
    for(int i=0;i<256;i++){data[i]=b.getSample(i%2,i/2);if(!std::isfinite(data[i]))return 65;}
    int skip=2*std::clamp(lag-clock.n,0,128);out.write((char*)(data+skip),(256-skip)*4);
   }
  }
 }
 r->setPlayHead(nullptr);return 0;
}
