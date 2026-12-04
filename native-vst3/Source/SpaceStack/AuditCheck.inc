// Exercises the actual JUCE rack. Abort at the first invariant violation.
static void checkAudit(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
static void auditRack(){
 auto ptr=std::make_unique<Rack>();auto& r=*ptr;MidiBuffer midi;
 auto set=[&](String id,float raw){auto* p=r.state.getParameter(id);checkAudit(p!=nullptr,"parameter missing");p->setValueNotifyingHost(p->convertTo0to1(raw));};
 checkAudit(r.snapshot().factor==2,"new rack quality");
 r.add(3);r.add(3);
 for(int q:{1,2,4,0}){
  auto o=r.snapshot();o.factor=q;r.publish(o);
  int lag=q==2?64:q==4?96:0;
  checkAudit(r.getLatencySamples()==lag,"stacked distortion latency");
  for(int path:{0,1}){
   set("Wet",path?100:0);
   for(int id:{0,1})set(prefix(id)+OutputRail::keyFor(3,false),1);
   r.prepareToPlay(48000,17);
   AudioBuffer<float> signal(2,17);
   for(int start=0;start<170;start+=17){
    signal.clear();if(!start)signal.setSample(0,0,.25f);
    r.processBlock(signal,midi);
    for(int i=0;i<17;i++)checkAudit(std::abs(signal.getSample(0,i)-(start+i==lag?.25f:0.f))<1e-6,"quality bypass and dry alignment");
   }
  }
 }
 for(int id:{0,1})set(prefix(id)+OutputRail::keyFor(3,false),0);
 r.prepareToPlay(48000,128);
 AudioBuffer<float> live(2,128);float last=0,residual=0;
 for(int pass=0;pass<32;pass++){
  auto o=r.snapshot();o.factor=1<<(pass%3);r.publish(o);
  for(int block=0;block<4;block++){
   live.clear();for(int i=0;i<128;i++)live.setSample(0,i,.12f*std::sin(.08f*(pass*512+block*128+i)));
   r.processBlock(live,midi);
   if(pass&&block==0)checkAudit(std::abs(live.getSample(0,0)-last)<1e-6,"switch boundary");
   for(int i=0;i<128;i++){float v=std::abs(live.getSample(1,i));residual=std::max(residual,v);checkAudit(std::isfinite(live.getSample(0,i))&&v<1e-10,"switch isolation");}
   last=live.getSample(0,127);
  }
 }
 r.remove(1);r.remove(0);
 std::cout<<"Silent channel peak "<<residual<<std::endl;auto settings=r.snapshot();settings.factor=4;r.publish(settings);
 MemoryBlock ultra;r.getStateInformation(ultra);
 settings.factor=2;settings.locked=true;r.publish(settings);
 r.restore(ultra.getData(),int(ultra.getSize()),true);
 checkAudit(r.snapshot().factor==2&&r.snapshot().locked,"locked chain");
 r.setStateInformation(ultra.getData(),int(ultra.getSize()));
 checkAudit(r.snapshot().factor==4&&!r.snapshot().locked,"session recall");
 settings.locked=false;r.publish(settings);
 std::cout<<"Quality recall, lock and stacked bypass timing passed"<<std::endl;
 std::map<String,bool> ids;std::map<int,bool> hashes;
 for(auto* p:r.getParameters()){auto* q=dynamic_cast<AudioProcessorParameterWithID*>(p);checkAudit(q&&ids.emplace(q->paramID,true).second&&hashes.emplace(q->paramID.hashCode()&0x7fffffff,true).second,"parameter ID collision");}
 std::cout<<ids.size()<<" distinct parameter IDs and masked hashes\n";
 r.add(2);set("S1_irTone",-37);set("S1_tone",73);MemoryBlock old;r.getStateInformation(old);
 auto legacy=AudioProcessor::getXmlFromBinary(old.getData(),int(old.getSize()));legacy->setAttribute("schema",2);
 auto* tone=legacy->getChildByAttribute("id","S1_irTone");legacy->removeChildElement(tone,true);
 MemoryBlock migrated;AudioProcessor::copyXmlToBinary(*legacy,migrated);r.setStateInformation(migrated.getData(),int(migrated.getSize()));
 checkAudit(std::abs(r.state.getRawParameterValue("S1_irTone")->load()-73)<.02,"legacy convolver tone");
 r.setStateInformation(old.getData(),int(old.getSize()));checkAudit(std::abs(r.state.getRawParameterValue("S1_irTone")->load()+37)<.02&&std::abs(r.state.getRawParameterValue("S1_tone")->load()-73)<.02,"tone independence");r.remove(0);
 int cases=0;double maxPeak=0;
 for(int rate:{44100,48000,88200,96000,192000}){
 r.prepareToPlay(rate,64);
 for(int k=0;k<15;k++){
 r.add(k);checkAudit(r.getLatencySamples()==(k==0?31:k==2?128:k==3?quality::latency(r.snapshot().factor):0),"latency report");
 Random rng(165+k);int t=0;
 for(int n:{1,7,16,31,32,64,127,128,255,256,511,512,1024,2048,4097}){
 AudioBuffer<float> b(2,n);b.clear();
 for(int mode=0;mode<6;mode++){
 for(int i=0;i<n;i++,t++){
 float x=mode==0?0:mode==1?(i==0?1.f:0.f):mode==2?.03f:mode==3?2*rng.nextFloat()-1:mode==4?1.4f*std::sin(.00001*t*t):.4f*std::sin(440.*t/rate);
 b.setSample(0,i,x);b.setSample(1,i,mode==5?-x:x);}
 midi.addEvent(MidiMessage::noteOn(1,60,(uint8)90),n-1);r.processBlock(b,midi);
 for(int c=0;c<2;c++)for(int i=0;i<n;i++){double x=b.getSample(c,i);checkAudit(std::isfinite(x),"nonfinite");maxPeak=std::max(maxPeak,std::abs(x));}
 ++cases;
 }}
 r.remove(0);}
 std::cout<<"All 15 module defaults passed at "<<rate<<" Hz\n"<<std::flush;
 }
 std::cout<<cases<<" signal blocks finite, largest unguarded sample "<<maxPeak<<"\n";
 r.prepareToPlay(48000,64);
 set("Protect",1);AudioBuffer<float> big(2,70001);
 for(int c=0;c<2;c++)for(int i=0;i<big.getNumSamples();i++)big.setSample(c,i,2.f);
 r.processBlock(big,midi);checkAudit(big.getMagnitude(0,big.getNumSamples())<.99f,"oversized block skipped guard");
 checkAudit(big.getSample(0,70000)>.98f,"oversized tail missing");
 set("Protect",0);r.add(6);auto id=[](int i){return prefix(0)+fx5::key(6,i);};
 set(id(2),1000);set(id(4),20);set(id(5),3);set(id(6),7);r.prepareToPlay(48000,64);
 for(int c=0;c<2;c++)for(int i=0;i<big.getNumSamples();i++)big.setSample(c,i,.01f*std::sin(2*3.141592653589793*1000*i/48000));
 r.processBlock(big,midi);float resonance=big.getMagnitude(0,big.getNumSamples());std::cout<<"96 dB/oct Q20 peak with 0.01 input "<<resonance<<"\n";
 checkAudit(resonance<.4f&&resonance>.005f,"cascade resonance");
 r.remove(0);r.add(5);set(prefix(0)+fx5::key(5,2),1);r.add(5,0);
 checkAudit(r.snapshot().count==2&&r.state.getRawParameterValue(prefix(1)+fx5::key(5,2))->load()==1,"duplicate settings");
 for(int i=2;i<16;i++)r.add(5);
 r.add(4);checkAudit(r.snapshot().count==16,"capacity");
 AudioBuffer<float> b(2,127);b.clear();r.processBlock(b,midi);
 MemoryBlock saved;r.getStateInformation(saved);r.move(0,15);r.setStateInformation(saved.getData(),int(saved.getSize()));checkAudit(r.snapshot().ids[0]==0,"full recall");
 auto xml=AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));
 auto* first=xml->getChildByName("Chain")->getFirstChildElement();first->setAttribute("id","oops");
 MemoryBlock corrupt;AudioProcessor::copyXmlToBinary(*xml,corrupt);int rev=r.revision.load();r.setStateInformation(corrupt.getData(),int(corrupt.getSize()));checkAudit(r.revision.load()==rev,"bad slot accepted");
 std::cout<<"Oversized blocks, EQ resonance, duplicate, full rack and invalid slot tests passed\n";
}
static void deepAudit(){
 auto ptr=std::make_unique<Rack>();auto& r=*ptr;MidiBuffer midi;
 auto set=[&](String id,float raw){auto* p=r.state.getParameter(id);checkAudit(p!=nullptr,"missing");p->setValueNotifyingHost(p->convertTo0to1(raw));};
 r.prepareToPlay(48000,128);
 // Compare every parameter in one complete bank after perturbation and restore.
 Random random(165);std::vector<float> captured;
 for(auto* p:r.getParameters()){p->setValueNotifyingHost(random.nextFloat());captured.push_back(p->isBoolean()?float(p->getValue()>=.5f):p->getValue());}
 MemoryBlock state;r.getStateInformation(state);
 for(auto* p:r.getParameters())p->setValueNotifyingHost(p->getDefaultValue());
 r.setStateInformation(state.getData(),int(state.getSize()));
 int idx=0,errors=0;for(auto* p:r.getParameters()){auto expected=captured[idx++];if(std::abs(p->getValue()-expected)>=.00002f){if(errors++<25)std::cerr<<"MISMATCH "<<p->getName(100)<<" expected "<<expected<<" got "<<p->getValue()<<" revision "<<r.revision.load()<<std::endl;}}checkAudit(!errors,"parameter mismatch");
 for(auto* p:r.getParameters())if(p->isBoolean())checkAudit(p->getValue()==0||p->getValue()==1,"noncanonical restored switch");
 std::cout<<idx<<" randomised parameter values restored\n";
 for(auto* p:r.getParameters())p->setValueNotifyingHost(p->getDefaultValue());
 AudioBuffer<float> b(2,128);
 for(int k:{0,2}){
 r.add(k);set(prefix(0)+OutputRail::keyFor(k,false),1);r.prepareToPlay(48000,128);
 for(int block=0;block<4;block++){b.clear();if(!block)b.setSample(0,0,.5f);r.processBlock(b,midi);
 for(int i=0;i<128;i++)checkAudit(std::abs(b.getSample(0,i)-(128*block+i==r.getLatencySamples()?.5f:0.f))<1e-5,"bypass impulse latency");}
 r.remove(0);}
 r.add(0);r.add(2);set("Wet",0);r.prepareToPlay(48000,128);
 for(int block=0;block<4;block++){b.clear();if(!block)b.setSample(0,0,.5f);r.processBlock(b,midi);
 for(int i=0;i<128;i++)checkAudit(std::abs(b.getSample(0,i)-(128*block+i==159?.5f:0.f))<1e-5,"rack dry latency");}
 r.remove(0);r.remove(1);set("Wet",100);
 std::cout<<"Measured bypass delays 31 and 128, global dry delay 159 samples\n";
 // Non-commuting stages distinguish actual audio order from cosmetic sorting.
 // This check compares output energy. Disable the new wet level matching for that measurement.
 r.add(5);r.add(3);set("S2_matchGain",0);set("S2_fx3p8",100);set(prefix(0)+fx5::key(5,1),-18);set(prefix(1)+fx5::key(3,7),85);
 auto render=[&](){r.prepareToPlay(48000,128);double energy=0;
 for(int n=0;n<80;n++){for(int i=0;i<128;i++)for(int c=0;c<2;c++)b.setSample(c,i,.5f*std::sin(.05*(128*n+i)));
 r.processBlock(b,midi);if(n>60)energy+=b.getRMSLevel(0,0,128);}return energy;};
 double first=render();r.move(1,0);double reversed=render();r.move(1,1);double back=render();
 checkAudit(std::abs(first-reversed)>.1&&std::abs(first-back)<1e-5,"audio order");
 r.remove(0);r.remove(1);std::cout<<"Nonlinear chain order and repeat render passed\n";
 r.add(7);auto layout=r.getBusesLayout();layout.inputBuses.set(1,AudioChannelSet::stereo());checkAudit(r.setBusesLayout(layout),"sidechain bus");
 for(int j=0;j<6;j++)for(int a:{7,8})set(prefix(0)+fx5::key(7,14+12*j+a),1);
 r.prepareToPlay(48000,128);AudioBuffer<float> side(4,128);
 for(int n=0;n<250;n++){side.clear();for(int i=0;i<128;i++)side.setSample(2,i,.9f);r.processBlock(side,midi);}
 checkAudit(r.slots[0]->extra.meter[1].load()<-5,"external key");r.remove(0);
 layout.inputBuses.set(1,AudioChannelSet::disabled());checkAudit(r.setBusesLayout(layout),"disable key");
 r.add(3);midi.addEvent(MidiMessage::noteOn(1,72,(uint8)100),64);b.clear();r.processBlock(b,midi);
 checkAudit(r.slots[0]->extra.dsp.key==2,"MIDI key tracking");r.remove(0);
 std::cout<<"JUCE external stereo bus and MIDI note routing passed\n";
 r.add(2);auto& conv=r.slots[0]->conv;
 set("S1_blend",100);set("S1_predelay",50);set("S1_ir",4);
 for(int hz:{44100,48000,88200,96000,192000}){
  r.prepareToPlay(hz,128);int first=-1;
  for(int pos=0;pos<hz/5;pos+=128){
   b.clear();if(!pos)b.setSample(0,0,1);r.processBlock(b,midi);
   for(int j=0;j<128;j++)if(first<0&&std::abs(b.getSample(0,j))>1e-6)first=pos+j;
  }
  checkAudit(first>=128+hz/20&&first<128+hz/20+hz/100,"first-block wet pre-delay");
 }
 std::cout<<"Convolver first transient, fully wet and 50 ms pre-delay passed at five rates"<<std::endl;
 set("S1_blend",28);set("S1_predelay",0);r.prepareToPlay(48000,128);
 for(int j=0;j<cv::bonus.size();j++){conv.factory(j);checkAudit(conv.user.getSize()>44&&conv.filename==cv::bonus[j],"bonus IR");}
 r.getStateInformation(state);auto bytes=conv.user.getSize();r.remove(0);r.setStateInformation(state.getData(),int(state.getSize()));
 checkAudit(conv.user.getSize()==bytes&&conv.current!=nullptr,"embedded IR restore");r.remove(0);
 std::cout<<"Eight bonus IR resources and embedded impulse recall passed\n";
 for(int k=0;k<=15;k++){
 if(k<15)r.add(k);else for(int j=0;j<15;j++)r.add(j);
 r.prepareToPlay(48000,128);std::vector<double> times;double total=0;
 for(int n=0;n<550;n++){
 for(int i=0;i<128;i++){float x=.05f*std::sin(.047*(128*n+i));b.setSample(0,i,x);b.setSample(1,i,-.7f*x);}
 auto start=std::chrono::steady_clock::now();r.processBlock(b,midi);
 double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
 if(n>=50){times.push_back(us);total+=us;}
 for(int c=0;c<2;c++)for(int i=0;i<128;i++)checkAudit(std::isfinite(b.getSample(c,i)),"timing output");}
 std::sort(times.begin(),times.end());std::cout<<"TIMING "<<k<<" "<<total/500<<" "<<times[494]<<" "<<times.back()<<"\n";
 while(r.snapshot().count)r.remove(r.snapshot().ids[0]);}
 r.add(5);r.add(3);std::atomic<bool> done{false},bad{false};std::atomic<int> blocks{0};
 std::thread audio([&]{while(!done){for(int c=0;c<2;c++)for(int i=0;i<128;i++)b.setSample(c,i,.12f);r.processBlock(b,midi);if(!std::isfinite(b.getSample(0,127)))bad=true;++blocks;}});
 while(!blocks.load())std::this_thread::yield();
 for(int i=0;i<300;i++){r.move(0,i%2);if(i%10==0){r.add(5,0);r.remove(2);}if(i%50==0){MemoryBlock s;r.getStateInformation(s);r.setStateInformation(s.getData(),int(s.getSize()));}}
 done=true;audio.join();checkAudit(!errors,"parameter mismatch");checkAudit(!bad,"routing stress");std::cout<<"Concurrent edits passed across "<<blocks<<" audio blocks\n";
}
static void repeatAudit(){
 auto ptr=std::make_unique<Rack>();auto& r=*ptr;MidiBuffer midi;
 auto fixture=File::getCurrentWorkingDirectory().getChildFile("evidence/schema2.stack");
 checkAudit(r.loadFile(fixture),"actual old chain load");
 checkAudit(r.snapshot().count==2&&std::abs(r.state.getRawParameterValue("S1_tone")->load()-71)<.01&&std::abs(r.state.getRawParameterValue("S2_irTone")->load()-42)<.01,"actual old tones");
 r.remove(0);r.remove(1);
 std::cout<<"Previous revision schema 2 fixture passed\n";
 impulse::V impulses[4]={{1},{2},{3},{4}};cv::Pair pair(impulses,4);float out[2]{};
 for(int i=0;i<=128;i++)pair.run(i?0:1,i?0:.25f,out);
 checkAudit(std::abs(out[0]-1.75)<1e-5&&std::abs(out[1]-3)<1e-5,"four channel IR mapping");
 double worst=0;
 for(int k=0;k<15;k++){
 r.add(k);
 auto render=[&](bool irregular){
 r.prepareToPlay(48000,128);std::vector<float> output;
 int pos=0,block=0;int sizes[]={1,17,63,257,511,1025,7};
 AudioBuffer<float> empty(2,0);r.processBlock(empty,midi);
 while(pos<24000){int n=std::min(24000-pos,irregular?sizes[block++%7]:128);AudioBuffer<float> b(2,n);
 for(int i=0;i<n;i++){float x=.25f*std::sin(.042*(pos+i))+.08f*std::cos(.31*(pos+i));b.setSample(0,i,x);b.setSample(1,i,x*.6f);}
 r.processBlock(b,midi);for(int i=0;i<n;i++)for(int c=0;c<2;c++)output.push_back(b.getSample(c,i));pos+=n;}
 return output;};
 auto a=render(false),b=render(true);double delta=0;for(size_t i=0;i<a.size();i++){checkAudit(std::isfinite(a[i])&&std::isfinite(b[i]),"repeat finite");delta=std::max(delta,double(std::abs(a[i]-b[i])));}
 if(delta>1e-5)std::cerr<<"Partition mismatch "<<k<<" "<<delta<<"\n";
 worst=std::max(worst,delta);r.remove(0);}
 std::cout<<"Four-channel routing passed. Worst fixed versus irregular render difference "<<worst<<"\n";checkAudit(worst<1e-5,"block partition dependence");
}
