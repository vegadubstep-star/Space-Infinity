static void toolsCheck(){
 auto ptr=std::make_unique<Rack>();auto& r=*ptr;
 r.prepareToPlay(48000,128);r.checkpoint();r.add(3);r.checkpoint();
 auto set=[&](String key,float value){auto* p=r.state.getParameter(key);p->setValueNotifyingHost(p->convertTo0to1(value));};
 set("S1_fx3p7",75);r.checkpoint();r.travel(false);
 checkAudit(*r.state.getRawParameterValue("S1_fx3p7")<70,"undo drive");
 r.travel(true);checkAudit(*r.state.getRawParameterValue("S1_fx3p7")>74,"redo drive");
 r.compare(1);r.add(3);r.move(1,0);r.checkpoint();
 auto preset=ValueTree::fromXml(r.module(0).toXmlString());
 checkAudit(r.applyModule(1,r.slots[1]->uid,preset),"preset round trip");
 checkAudit(*r.state.getRawParameterValue("S2_fx3p7")>74,"duplicate settings");
 auto previous=preset.createCopy();
 for(int j=149;j<170;j++)previous.removeChild(previous.getChildWithProperty("key",fx5::key(6,j)),nullptr);
 checkAudit(r.applyModule(1,r.slots[1]->uid,previous),"pre-steep module recall");
 auto bad=preset.createCopy();bad.getChild(0).setProperty("value","nan",nullptr);
 checkAudit(!r.applyModule(1,r.slots[1]->uid,bad),"reject corrupt preset");
 r.add(2);r.slots[2]->conv.factory(0);auto ir=r.module(2);r.add(2);
 checkAudit(!r.applyModule(2,r.slots[2]->uid,preset),"reject wrong type");
 checkAudit(r.applyModule(3,r.slots[3]->uid,ValueTree::fromXml(ir.toXmlString())),"IR paste");
 checkAudit(r.module(3)["irData"].toString()==ir["irData"].toString()&&ir["irData"].toString().isNotEmpty(),"embedded IR");
 r.compare(0);checkAudit(r.snapshot().count==1,"A recall");
 MemoryBlock session;r.getStateInformation(session);r.setStateInformation(session.getData(),int(session.getSize()));
 r.compare(1);checkAudit(r.snapshot().count==4&&r.snapshot().ids[0]==1,"B session recall");
 r.compare(0);r.remove(0);r.checkpoint();r.travel(false);checkAudit(r.snapshot().count==1,"undo removal");
 r.travel(true);checkAudit(!r.snapshot().count,"redo removal");
 for(double rate:{44100.,48000.,96000.,192000.}){
  GainMatch m;m.prepare(rate);
  for(int i=0;i<rate*3;i++)m.tick(.04,.64,2,128,true);
  checkAudit(std::abs(m.gain-.5)<.001,"manual trim independence");
  for(int i=0;i<rate*3;i++)m.tick(.04,.00001,1,0,true);
  checkAudit(m.gain<=3.982,"gain cap");
  for(int i=0;i<rate*3;i++)m.tick(0,0,1,0,false);
  checkAudit(std::abs(m.gain-1)<.001,"disable recovery");
 }
 r.add(3);set("S1_matchGain",1);set("S1_fx3p7",25);set("S1_fx3p8",100);r.prepareToPlay(48000,128);
 AudioBuffer<float> audio(2,128);MidiBuffer midi;double in=0,out=0;
 for(int block=0;block<1800;block++){
  for(int i=0;i<128;i++){float x=.4f*std::sin(2*fx5::pi*(block*128+i)/48.);if(block>1600)in+=x*x;
   audio.setSample(0,i,x);audio.setSample(1,i,x);}
  r.processBlock(audio,midi);
  if(block>1600)for(int i=0;i<128;i++){double y=audio.getSample(0,i);out+=y*y;}
 }
 std::cout<<"Auto Gain steady sine error "<<10*std::log10(out/in)<<" dB"<<std::endl;
 checkAudit(std::abs(10*std::log10(out/in))<.1,"rack match");
 std::cout<<"A/B session, undo/redo, preset validation, duplicate and embedded IR passed"<<std::endl;
}
