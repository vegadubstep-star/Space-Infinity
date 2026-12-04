// Read interleaved stereo float32 at 48 kHz and compensate reported latency.
template<class Make> int referenceCheck(Make make){
 std::ifstream in("dry.raw",std::ios::binary);
 std::vector<float> src(2*48000*20);
 if(!in.read(reinterpret_cast<char*>(src.data()),src.size()*sizeof(float)))return 51;
 for(int k:{3,8,10}){
  TestClock clock;auto p=make();p->setPlayHead(&clock);
  XmlElement rack("SpaceStack");rack.setAttribute("schema",3);rack.setAttribute("quality",2);
  auto* slot=rack.createNewChildElement("Chain")->createNewChildElement("Slot");
  slot->setAttribute("id",k);slot->setAttribute("type",k);
  if(k==3)for(int i:{7,8}){
   auto* value=rack.createNewChildElement("PARAM");value->setAttribute("id","S4_fx3p"+String(i));value->setAttribute("value",i==7?35:100);
  }
  MemoryBlock data,state;AudioProcessor::copyXmlToBinary(rack,data);
  XmlElement wrapper("VST3PluginState");wrapper.createNewChildElement("IComponent")->addTextElement(data.toBase64Encoding());
  AudioProcessor::copyXmlToBinary(wrapper,state);p->setStateInformation(state.getData(),int(state.getSize()));
  p->prepareToPlay(48000,128);int delay=p->getLatencySamples();
  if(delay!=(k==3?32:0))return 52;
  std::ofstream out(std::to_string(k)+".raw",std::ios::binary);
  AudioBuffer<float> b(2,128);MidiBuffer midi;
  for(int n=0;n<960000+delay;n+=128){
   clock.samples=n;
   for(int i=0;i<128;i++)for(int c=0;c<2;c++)b.setSample(c,i,n+i<960000?src[2*(n+i)+c]:0);
   p->processBlock(b,midi);
   for(int i=0;i<128;i++)if(n+i>=delay&&n+i<960000+delay)for(int c=0;c<2;c++){
    float v=b.getSample(c,i);if(!std::isfinite(v)||!out.write(reinterpret_cast<char*>(&v),sizeof(v)))return 53;
   }
  }
  p->releaseResources();p->setPlayHead(nullptr);
 }
 return 0;
}
