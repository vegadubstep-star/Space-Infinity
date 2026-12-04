// Developer probe. Feed a 48 kHz stereo float loop via dry.raw.
// Keep the input and playback gain identical across all positions.
static int mixAudit(){
 std::ifstream f("dry.raw",std::ios::binary);f.seekg(300000*2*sizeof(float));
 std::vector<float> loop(96000);if(!f.read((char*)loop.data(),384000))return 1;
 std::ofstream file("audit.raw",std::ios::binary);
 auto r=std::make_unique<Rack>();MidiBuffer midi;AudioBuffer<float> b(2,128);
 auto set=[&](String id,float val){auto* p=r->state.getParameter(id);if(!p)throw std::runtime_error(id.toStdString());p->setValueNotifyingHost(p->convertTo0to1(val));};
 for(int test=0;test<12;test++){
  int kind[]={0,5,6,7,8,13,13,13,13,14,8,3};int k=kind[test];
  r->add(k);set("Wet",100);
  auto fx=[&](int i,float v){set("S1_"+fx5::key(k,i),v);};
  String mix="Wet";
  if(k==0){set("S1_fHz",1200);mix="S1_fMix";}
  if(k==5){fx(8,160);fx(9,25);mix="S1_fx5p10";}
  if(k==6){fx(2,180);fx(5,4);fx(6,7);fx(149,1);}
  if(k==7)fx(6,-14);
  if(k==8){for(int j:{2,13,17})fx(j,-27);if(test==4)mix="S1_fx8p6";}
  if(k==13){fx(2,test-5);mix="S1_fx13p3";}
  if(k==14){fx(2,20);for(int j=0;j<64;j++)fx(10+j,fx5::gateLevel(0,j));mix="S1_fx14p9";}
  if(test==11){fx(7,55);fx(8,65);r->add(1);r->add(9);r->add(10);}
  if(k!=14&&test!=11)set("S1_matchGain",1);
  r->prepareToPlay(48000,128);
  // Five settled positions then an uninterrupted four seconds each way.
  for(int pass=0;pass<6;pass++){
   int length=pass==5?384000:192000;
   if(pass<5)set(mix,25.f*pass);
   for(int n=0;n<length;n+=128){
    if(pass==5)set(mix,100.f*std::abs(1.f-n/192000.f));
    for(int i=0;i<128;i++)for(int c=0;c<2;c++)b.setSample(c,i,loop[2*((n+i)%48000)+c]);
    r->processBlock(b,midi);
    if(pass==5||n>=144000)for(int i=0;i<128;i++)for(int c=0;c<2;c++){
     float x=b.getSample(c,i);if(!std::isfinite(x))return 2;file.write((char*)&x,4);
    }
   }
  }
  for(int id=0;id<(test==11?4:1);id++)r->remove(id);
  file.flush();std::cout<<"Completed "<<test<<std::endl;
 }
 return file?0:3;
}
