#include <iomanip>
// Additional release regression cases. Uses real rack state, meters and DSP.
static void reviewCheck(){
 int number=0;
 auto pass=[&](bool ok,const char* name){checkAudit(ok,name);std::cout<<"REVIEW "<<++number<<" "<<name<<std::endl;};
 auto ptr=std::make_unique<Rack>();auto& r=*ptr;MidiBuffer midi;
 auto set=[&](String id,float x){auto* p=r.state.getParameter(id);p->setValueNotifyingHost(p->convertTo0to1(x));};
 auto val=[&](String id){return r.state.getRawParameterValue(id)->load();};
 auto block=[&](int n,float l,float right){
  AudioBuffer<float> b(2,n);b.clear();if(n){b.setSample(0,0,l);b.setSample(1,0,right);}r.processBlock(b,midi);return b;};
 r.add(5);
 auto meter=[&](int n){
  r.prepareToPlay(48000,n);
  for(int i=0;i<4096;i+=n)block(n,i?0:1,i?0:.5f);
  return std::array<float,3>{r.peak.load(),r.rms.load(),r.slots[0]->peaks[0].load()};
 };
 auto a=meter(16),b=meter(1024);
 std::cout<<"Peak by buffer "<<std::setprecision(10)<<a[0]<<" "<<b[0]<<std::endl;pass(std::abs(a[0]-b[0])<1e-6&&a[0]>.8&&a[0]<1,"Master peak decay independent of buffer size");
 pass(a[1]==b[1]&&a[1]>0,"Master RMS independent of buffer boundaries");
 pass(a[2]==b[2]&&a[2]<1,"Module peak decay independent of buffer size");
 pass(r.overload&&r.slots[0]->clipped[0]&&!r.slots[0]->clipped[1],"Single sample clip held independently after meter falls");
 r.overload=false;r.slots[0]->clipped[0]=false;block(64,0,0);
 pass(!r.overload&&!r.slots[0]->clipped[0],"Clearing clip during decay does not relatch stale peak");
 r.prepareToPlay(96000,17);pass(!r.peak&&!r.rms&&!r.overload&&!r.slots[0]->peaks[0],"Rate change clears stale meter readings");
 auto invalid=block(17,NAN,INFINITY);pass(invalid.getMagnitude(0,17)==0,"Non-finite main input silenced");
 pass(block(17,.4f,-.4f).getSample(0,0)==.4f,"Valid audio recovers immediately");
 set("Protect",1);auto limited=block(17,4,-4);
 pass(limited.getSample(0,0)>.98&&limited.getSample(0,0)<.99&&limited.getSample(1,0)==-limited.getSample(0,0),"Clip guard symmetric on both polarities");
 set("Protect",0);r.remove(0);r.prepareToPlay(48000,128);
 AudioBuffer<float> dc(2,48000);for(int i=0;i<48000;i++){dc.setSample(0,i,.5f);dc.setSample(1,i,0);}
 r.processBlock(dc,midi);pass(std::abs(r.rms-std::sqrt(.125*(1-std::exp(-1/.3))))<1e-6,"Stereo RMS matches analytic 300 ms power average");
 r.add(5);r.add(5);set("Wet",63);
 MemoryBlock data;r.captureState(data,false);
 auto original=ValueTree::fromXml(*AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize())));
 auto reject=[&](auto mutate){
  auto t=original.createCopy(),c=t.getChildWithName("Chain");mutate(t,c);
  MemoryBlock bad;AudioProcessor::copyXmlToBinary(*t.createXml(),bad);int rev=r.revision;
  r.restore(bad.getData(),int(bad.getSize()),true);
  return r.revision==rev&&r.snapshot().count==2&&val("Wet")==63;
 };
 pass(reject([](auto t,auto){t.setProperty("schema","3junk",nullptr);}),"Malformed schema rejected without changing audio state");
 pass(reject([](auto t,auto){t.setProperty("schema",999,nullptr);}),"Unknown future schema rejected");
 pass(reject([](auto t,auto){t.setProperty("quality",3,nullptr);}),"Invalid quality factor rejected");
 pass(reject([](auto t,auto){t.setProperty("qualityLock",2,nullptr);}),"Invalid quality lock rejected");
 pass(reject([](auto t,auto c){t.appendChild(c.createCopy(),nullptr);}),"Ambiguous duplicate chain rejected");
 pass(reject([](auto,auto c){c.getChild(1).setProperty("uid",c.getChild(0)["uid"],nullptr);}),"Duplicate module identities rejected");
 pass(reject([](auto,auto c){c.getChild(1).setProperty("id",0,nullptr);}),"Duplicate slot rejected");
 pass(reject([](auto,auto c){c.getChild(1).setProperty("type",99,nullptr);}),"Unknown effect type rejected");
 pass(reject([](auto t,auto){t.appendChild(t.getChildWithProperty("id","Wet").createCopy(),nullptr);}),"Duplicate parameter rejected");
 pass(reject([](auto t,auto){t.getChildWithProperty("id","Wet").setProperty("value","inf",nullptr);}),"Infinite parameter rejected");
 pass(reject([](auto,auto c){auto s=c.getChild(0);s.setProperty("type",2,nullptr);s.setProperty("irData","900000000.",nullptr);}),"Oversized embedded impulse declaration rejected");
 pass(reject([](auto,auto c){auto s=c.getChild(0);s.setProperty("type",2,nullptr);s.setProperty("irData","100.A",nullptr);}),"Truncated embedded impulse rejected");
 r.remove(0);r.remove(1);r.add(2);auto& unit=r.slots[0]->conv;unit.factory(0);
 auto old=unit.user;auto name=unit.filename;
 auto file=File::getSpecialLocation(File::tempDirectory).getChildFile(Uuid().toString()+".wav");
 file.replaceWithText("not audio");unit.load(file);file.deleteFile();
 pass(unit.user==old&&unit.filename==name,"Bad file import keeps previous working impulse");
 pass(cv::Unit::validEmbedded(r.module(0)),"Valid embedded stereo impulse accepted");
 auto fake=r.module(0);fake.setProperty("irData",MemoryBlock("bad",3).toBase64Encoding(),nullptr);
 pass(!r.applyModule(0,r.slots[0]->uid,fake)&&unit.user==old,"Valid base64 containing invalid audio rejected");
 auto preset=r.module(0);auto truncated=preset.createCopy();truncated.removeChild(0,nullptr);
 pass(!r.applyModule(0,r.slots[0]->uid,truncated),"Incomplete module preset rejected atomically");
 auto stale=r.slots[0]->uid;r.remove(0);r.add(2);
 pass(!r.applyModule(0,stale,preset),"Stale preset dialog cannot overwrite a reused slot");
 r.add(2,0);pass(r.slots[0]->uid!=r.slots[1]->uid,"Duplicated modules receive separate identities");
 r.remove(1);r.remove(0);r.add(5);
 r.checkpoint();set("Wet",40);r.checkpoint();r.travel(false);set("Wet",72);r.checkpoint();r.travel(true);
 pass(val("Wet")==72,"New edit after Undo discards obsolete Redo branch");
 r.compare(1);set("Wet",18);r.checkpoint();r.compare(0);r.travel(false);
 pass(val("Wet")==63,"A history survives independent B edits");
 r.compare(1);for(int repeat=0;repeat<20;repeat++){r.compare(0);r.compare(1);}pass(val("Wet")==18,"B retains its own master mix");
 r.remove(0);r.add(7);auto layout=r.getBusesLayout();layout.inputBuses.set(1,AudioChannelSet::stereo());
 checkAudit(r.setBusesLayout(layout),"review sidechain setup");
 for(int j=0;j<6;j++){set(prefix(0)+fx5::key(7,21+12*j),1);set(prefix(0)+fx5::key(7,22+12*j),1);}
 r.prepareToPlay(48000,128);AudioBuffer<float> side(4,128);side.clear();side.setSample(2,0,INFINITY);side.setSample(3,0,NAN);r.processBlock(side,midi);
 for(int i=0;i<128;i++)side.setSample(2,i,.9f);
 for(int n=0;n<120;n++)r.processBlock(side,midi);
 pass(r.slots[0]->extra.meter[1]<-4,"External detector recovers after invalid sidechain samples");
 pass(std::isnan(side.getSample(3,0)),"Sidechain input buffer remains untouched");
 layout.inputBuses.set(1,AudioChannelSet::disabled());r.setBusesLayout(layout);r.remove(0);
 auto defaults=[](int k){fx5::V p{};int i=0;for(auto s:fx5::specs(k))p[i++]=s.d;return p;};
 fx5::Engine e;auto p=defaults(5);p[2]=1;e.prepare(5,48000);
 auto tick=[&](float l,float right){e.tick(l,right,p);return std::array<float,2>{l,right};};
 auto y=tick(.3f,.7f);pass(y[0]==-.3f&&y[1]==.7f,"Utility left polarity leaves right channel unchanged");
 p=defaults(5);p[9]=100;e.prepare(5,48000);y=tick(.3f,.7f);
 pass(y[0]==0&&y[1]==.7f,"Utility hard right balance");
 p=defaults(5);p[6]=1;p[7]=200;e.prepare(5,48000);
 for(int i=0;i<48000;i++)y=tick(.4f,-.4f);
 pass(std::abs(y[0])+std::abs(y[1])<1e-5,"Mono bass removes steady low side content");
 p=defaults(6);p[2+7*7+6]=1;e.prepare(6,48000);y=tick(.4f,-.4f);
 pass(y[0]==0&&y[1]==0,"Mid solo rejects pure side");
 p=defaults(6);p[2+14*7+6]=1;e.prepare(6,48000);y=tick(.4f,.4f);
 pass(y[0]==0&&y[1]==0,"Side solo rejects pure mid");
 p=defaults(6);p[3]=18;p[7]=1;e.prepare(6,48000);y=tick(.4f,-.3f);
 pass(y[0]==.4f&&y[1]==-.3f,"Bypassed boosted EQ band is transparent");
 p=defaults(8);p[2]=-30;p[3]=10;e.prepare(8,48000);
 for(int i=0;i<48000;i++)tick(1,.2f);double compressed=e.simple.reduction[0];
 for(int i=0;i<96000;i++)tick(0,0);
 pass(compressed<-20&&std::abs(e.simple.reduction[0])<.1,"Simple compressor releases after silence");
 p=defaults(7);p[14+12+6]=1;e.prepare(7,48000);for(int i=0;i<24000;i++)tick(.8f,.8f);
 pass(e.gr[1]==0,"Advanced bypassed band applies zero gain reduction");
 p=defaults(13);p[3]=0;e.prepare(13,48000);y=tick(.37f,-.19f);
 pass(y[0]==.37f&&y[1]==-.19f,"Enhancer zero amount null");
 bool stable=true;for(int mode=0;mode<4;mode++){p[2]=mode;p[3]=100;e.prepare(13,48000);for(int i=0;i<8000;i++){y=tick(.5f,.5f);stable&=std::isfinite(y[0])&&y[0]==y[1];}}
 pass(stable,"All enhancer colours preserve centred input");
 p=defaults(14);p[2]=20;p[5]=0;p[10]=100;p[73]=25;
 pass(fx5::gateShape(p,0)==1&&fx5::gateShape(p,.999)==.25,"Custom gate retains first and last steps");
 pass(fx5::gateShape(p,-.001)==fx5::gateShape(p,.999),"Negative transport wraps gate pattern");
 p[3]=2;p[4]=1;e.prepare(14,48000);e.time.bar=3;e.time.ppq=2.25;tick(1,1);
 pass(std::abs(e.time.phase-.5)<1e-10,"Dotted gate follows three-beat bar");
 p[4]=2;e.time.ppq=1;for(int i=0;i<16;i++){e.time.ppq=1;tick(1,1);}
 pass(std::abs(e.time.phase-.5)<1e-10,"Triplet gate follows three-beat bar");
 for(int k:{11,12}){
  p=defaults(k);p[9]=8;p[5]=-90;e.prepare(k,48000);e.time.bpm=165;
  for(int i=0;i<48000;i++)y=tick(i==0,i==0);
  pass(std::abs(e.time.phase-.75)<1e-8&&std::isfinite(y[0]),k==11?"Phaser quarter-note clock at 165 BPM":"Flanger quarter-note clock at 165 BPM");
 }
 for(int bars:{2,4,8,16,32})for(int meter:{3,4}){
  p=defaults(11);p[9]=12+std::log2(bars);e.prepare(11,48000);e.time.bpm=165;e.time.bar=meter;
  for(int i=0;i<48000;i++)y=tick(.1f,-.1f);
  pass(std::abs(e.time.phase-165./(60*meter*bars))<1e-9&&std::isfinite(y[0]),"Phaser extended bar sync");
 }
 p=defaults(4);p[5]=1;p[6]=100;e.prepare(4,48000);
 // Fill all panned delay taps before checking a sustained signal. Their
 // initial arrivals deliberately differ in time and level across channels.
 for(int i=0;i<4800;i++)tick(.2f,-.2f);
 bool ok=true;for(int i=0;i<96000;i++){if(i%31==0)e.note(60);y=tick(.2f,-.2f);ok&=std::isfinite(y[0])&&std::abs(y[0]+y[1])<1e-5;}
 pass(ok&&std::abs(y[0])>.1,"Dense Flux retriggers preserve sustained opposite-polarity input");
 checkAudit(number==60,"review count");
}
