// Built-in chains use the same state loader as user chains. Values are in display units.
static StringArray factoryNames(){return {
 "01   Event Horizon   /   Big saw lead","02   Vector   /   Tight lead","03   Overdrive 96   /   Hard lead",
 "04   Night Shift   /   Offbeat bass","05   Foundation   /   Mono sub","06   Torque   /   Rolling bass",
 "07   Warehouse   /   Rave stab","08   Glass Echo   /   Trance pluck","09   Voltage   /   Acid line",
 "10   Aurora   /   Wide pad","11   Signal Eight   /   Gated pad","12   Afterglow   /   Breakdown chords",
 "13   Rolling Ping Pong   /   Trance lead","14   Diffuse Echo   /   Pluck and pad",
 "15   Lush Trance Hall   /   Breakdown pad"};}
bool loadFactory(int index){
 if(index<0||index>=factoryNames().size())return false;
 XmlElement root("SpaceStack");root.setAttribute("schema",3);root.setAttribute("quality",snapshot().factor);
 auto* chain=root.createNewChildElement("Chain");
 int id=-1,kind=-1;bool valid=true;
 auto put=[&](String key,double value){
  auto* p=state.getParameter(key);if(!p||!std::isfinite(value)){valid=false;return;}
  auto range=p->getNormalisableRange();if(value<range.start||value>range.end){valid=false;return;}
  auto* node=root.createNewChildElement("PARAM");node->setAttribute("id",key);node->setAttribute("value",value);
 };
 for(auto key:{"Input","Output","Protect"})put(key,state.getRawParameterValue(key)->load());
 auto raw=[&](String key,double v){put(prefix(id)+key,v);};
 auto p=[&](int n,double v){raw(fx5::key(kind,n),v);};
 auto add=[&](int k){kind=k;auto* slot=chain->createNewChildElement("Slot");slot->setAttribute("id",++id);slot->setAttribute("type",k);};
 auto eq=[&](double hp,double centre,double gain,double q,double air){
  add(6);if(hp){p(2,hp);p(5,4);p(6,1);p(149,1);}
  p(23,centre);p(24,gain);p(25,q);p(44,index==4?480:7400);p(45,air);
 };
 auto drive=[&](int mode,double amount,double mix,double lp){add(3);raw("matchGain",1);p(2,mode);p(7,amount);p(8,mix);if(lp){p(3,2);p(4,lp);p(5,.71);p(6,0);}};
 auto width=[&](double w,double mono){add(5);p(8,w);if(mono){p(6,1);p(7,mono);}};
 auto flux=[&](int voices,double detune,double mix,double size,double space){add(4);raw("matchGain",1);p(2,.22);p(3,voices);p(4,detune);p(6,mix);p(7,size);p(8,space);};
 auto chorus=[&](int mode,double rate,double depth,double mix){add(1);raw("mode",mode);raw("rate",rate);raw("depth",depth);raw("mix",mix);raw("width",92);raw("low",1);raw("cut",190);};
 auto echo=[&](int left,int right,double fb,double mix,double hp,double lp,bool ping){
  add(9);p(4,left);p(5,right);p(6,fb);p(7,ping);p(10,112);p(11,mix);p(14,-1);p(18,hp);p(19,lp);
 };
 auto room=[&](int plate,double pre,double decay,double mix,double hp,double lp){
  add(10);p(2,plate);p(3,pre);p(4,decay);p(5,decay>3?82:54);p(6,82);p(7,lp*.8);p(11,24);p(14,mix);p(16,-1.5);p(20,hp);p(21,lp);
 };
 auto ir=[&](int choice,double size,double mix,double hp,double lp){add(2);raw("ir",choice);raw("size",size);raw("blend",mix);raw("irWetHP",hp);raw("irWetLP",lp);raw("predelay",12);};
 auto enhance=[&](int colour,double amount){add(13);raw("matchGain",1);p(2,colour);p(3,amount);};
 auto motion=[&](int k,int sync,double depth,double centre,double feedback,double mix){add(k);p(3,depth);p(4,centre);p(5,feedback);p(6,mix);p(7,78);p(9,sync);};
 auto dynamics=[&](double low,double high,double ratio,double attack,double release,double mix){
  add(8);p(7,low);p(8,high);p(6,mix);for(int b:{2,13,17}){p(b,b==2?-19:-22);p(b+1,ratio);p(b+2,attack);p(b+3,release);}
 };
 switch(index){
 case 0:eq(108,370,-1.8,.85,1);flux(5,27,32,51,23);drive(0,21,22,10500);echo(6,5,34,19,270,7800,true);room(0,32,3.25,18,310,9400);width(97,145);break;
 case 1:eq(135,2100,3.5,.82,-.5);drive(3,48,55,9500);enhance(1,35);room(1,14,.64,16,370,6600);break;
 case 2:drive(3,51,54,8300);eq(118,3150,-2.6,1.45,.7);motion(12,14,68,.73,58,38);echo(3,5,21,12,330,6200,false);break;
 case 3:drive(0,49,58,3800);eq(26,285,-2.1,1.1,-1);enhance(1,35);width(78,155);break;
 case 4:width(0,0);drive(0,53,62,1100);eq(22,155,2.2,1,0);p(47,3);p(48,1);p(155,1);break;
 case 5:drive(2,51,58,4700);eq(27,510,3.8,.95,-1.8);dynamics(108,1800,3.4,12,57,72);width(88,145);break;
 case 6:eq(145,630,-1.7,1,.6);drive(4,26,35,7800);ir(8,72,19,310,6500);echo(3,6,23,15,300,7100,true);break;
 case 7:eq(155,1700,1,.9,1.1);chorus(1,.24,21,18);echo(6,8,39,26,380,8600,false);room(1,19,1.85,13,390,9800);break;
 case 8:drive(5,32,38,7600);eq(75,2900,-2.3,1.6,-1);motion(11,14,49,1150,45,40);echo(6,5,32,23,280,5600,true);break;
 case 9:eq(125,460,-2,.8,.8);chorus(2,.16,36,36);motion(11,16,42,820,16,15);room(0,39,5.4,29,340,8800);width(105,175);break;
 case 10:eq(115,350,-1,.8,.6);flux(4,19,24,38,18);add(14);p(2,20);p(3,2);p(5,0);p(6,98);p(7,3.2);
  for(int j=0;j<64;j++)p(10+j,fx5::gateLevel(0,j));
  echo(5,6,22,14,340,6800,false);room(1,18,1.2,11,320,7500);width(98,155);break;
 case 11:eq(145,540,-2.2,.83,-.6);ir(3,118,22,290,7200);echo(8,11,32,17,370,5700,false);room(0,48,6.1,31,390,7800);width(100,155);break;
 case 12:echo(6,5,36,22,230,7200,true);p(24,38);break;
 case 13:echo(6,8,43,25,260,6600,false);p(23,1);p(24,20);p(25,48);break;
 case 14:eq(115,420,-1.7,.85,.5);chorus(2,.17,28,22);
  echo(6,5,32,15,250,6900,true);p(23,1);p(24,25);p(25,35);
  room(2,25,5,29,250,7000);p(8,24);p(9,.26);p(25,25);break;
 }
 // Conservative final-module trims from paired 138/165 BPM renders.
 // Leave rack output and protection under the user's control.
 static constexpr double trim[]={2.6,.2,-.4,.4,.1,0,2.1,.9,.4,3.0,3.6,4.8,0,0,0};
 p(1,trim[index]);
 if(!valid)return false;
 MemoryBlock bytes;copyXmlToBinary(root,bytes);restore(bytes.getData(),int(bytes.getSize()),true);
 return snapshot().count==id+1;
}
