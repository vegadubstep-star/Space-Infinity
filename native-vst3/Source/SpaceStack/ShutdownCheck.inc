static int shutdownCheck(){
 using Clock=std::chrono::steady_clock;
 struct BlockedTransport:AudioPlayHead{
  mutable WaitableEvent entered,release;
  Optional<PositionInfo> getPosition()const override{entered.signal();release.wait(3000);return {};}
 };
 double worst=0;
 for(int round=0;round<20;round++){
  auto empty=std::make_unique<Rack>();empty->prepareToPlay(48000,64);
  std::unique_ptr<AudioProcessorEditor> a(empty->createEditor());
  if(!a->createComponentSnapshot(a->getLocalBounds()).isValid())return 82;
  auto other=std::make_unique<Rack>();std::unique_ptr<AudioProcessorEditor> b(other->createEditor());
  a.reset();empty.reset();
  if(!juce::SharedResourcePointer<Hardware::Textures>::getSharedObjectWithoutCreating())return 83;
  if(!b->createComponentSnapshot(b->getLocalBounds()).isValid())return 84;
  b.reset();other.reset();
  if(juce::SharedResourcePointer<Hardware::Textures>::getSharedObjectWithoutCreating())return 85;
 }
 std::cout<<"20 empty two-editor close cycles released all shared textures"<<std::endl;
 for(int round=0;round<12;round++){
  BlockedTransport host;auto rack=std::make_unique<Rack>();rack->prepareToPlay(48000,64);
  rack->add(9);rack->setPlayHead(&host);
  std::thread audio([&]{AudioBuffer<float> b(2,64);b.clear();MidiBuffer m;rack->processBlock(b,m);});
  bool started=host.entered.wait(2000);auto begin=Clock::now();rack->remove(0);
  double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
  host.release.signal();audio.join();rack->setPlayHead(nullptr);
  if(!started||ms>2000)return 81;
  rack->add(2);std::unique_ptr<AudioProcessorEditor> editor(rack->createEditor());
  auto* size=rack->state.getParameter("S1_size");size->setValueNotifyingHost(.96f);
  rack->state.getParameter("S1_minimum")->setValueNotifyingHost(1);
  Thread::sleep(47+round*4);
  begin=Clock::now();editor.reset();if(round%2)rack->remove(0);rack.reset();
  ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();worst=std::max(worst,ms);
 }
 std::cout<<"12 blocked transport removals and 12 editor/IR shutdowns passed. Worst teardown ms "<<worst<<std::endl;
 return 0;
}
