#pragma once
#include "Modules.h"
namespace fx5{
inline String key(int k,int i){return "fx"+String(k)+"p"+String(i);}
inline void parameters(State::ParameterLayout& l,String pre){
 const char* names[]={"Drive","Flux","Utility","EQ","Multi","Compressor","Delay","Reverb","Phaser","Flanger","Enhancer","Gate"};
 for(int k=3;k<=14;k++){int i=0;for(auto& s:specs(k)){
 ParameterID id{pre+key(k,i++),1};String name=pre+names[k-3]+" "+String(s.name);
 if(!s.menu.empty())l.add(std::make_unique<AudioParameterChoice>(id,name,StringArray::fromTokens(String(s.menu),"|",""),int(s.d)));
 else{NormalisableRange<float> range(float(s.a),float(s.b));
 if(s.a>0&&((k==9&&i>16)||(k==10&&i>18))){
  // True log mapping keeps tiny automation moves near 20 Hz serialisable.
  range=NormalisableRange<float>(float(s.a),float(s.b),
   [](float a,float b,float t){return a*std::pow(b/a,t);},
   [](float a,float b,float x){return std::log(x/a)/std::log(b/a);});
 }else if(s.a>0&&s.b/s.a>20)range.setSkewForCentre(float(std::sqrt(s.a*s.b)));
 l.add(std::make_unique<AudioParameterFloat>(id,name,range,float(s.d)));}}}}
struct Module{
 WetTap wetTap;State& st;Engine dsp;std::atomic<double> sr{48000};std::atomic<float> meter[6]{},ring[4][8192]{};std::atomic<float> tempo{120};std::atomic<float> position{0};std::atomic<unsigned> head{0};std::atomic<int> scopeViewers{0};
 static bool hasScope(int kind) noexcept{return kind==4||kind==5||kind==6||kind==7||kind==13;}
 State::AudioValue* raw[192]{};int count=0;
 explicit Module(State& s):st(s){}
 void prepare(int k,double hz){sr=hz;dsp.prepare(k,hz);wetTap.rate.store(hz);if(k==9||k==10)dsp.time.eq.tap=&wetTap;count=int(dsp.spec.size());for(int i=0;i<count;i++)raw[i]=st.audioRaw(key(k,i));}
 void process(AudioBuffer<float>& b,const MidiBuffer& midi,const float* a,const float* d,int offset=0){
 V p{};for(int i=0;i<count;i++)p[i]=raw[i]->load();
 auto it=midi.findNextSamplePosition(offset);auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);const bool capture=hasScope(dsp.type)&&scopeViewers.load(std::memory_order_relaxed)>0;unsigned h=capture?head.load(std::memory_order_relaxed):0;
 if(dsp.first)dsp.update(p);
 for(int i=0;i<b.getNumSamples();i++){
 while(it!=midi.end()&&(*it).samplePosition<=offset+i){auto m=*it;if(m.numBytes>=3&&(m.data[0]&0xf0)==0x90&&m.data[2])dsp.note(m.data[1]);++it;}
 if(capture){ring[0][h%8192].store(l[i],std::memory_order_relaxed);ring[1][h%8192].store(r[i],std::memory_order_relaxed);}dsp.tick(l[i],r[i],p,a&&std::isfinite(a[i])?a[i]:0,d&&std::isfinite(d[i])?d[i]:0);
 if(capture){ring[2][h%8192].store(l[i],std::memory_order_relaxed);ring[3][h%8192].store(r[i],std::memory_order_relaxed);++h;}}
 tempo.store(float(dsp.time.bpm));position.store(float(dsp.time.phase));if(capture)head.store(h,std::memory_order_release);for(int j=0;j<6;j++)meter[j].store(float(dsp.type==8?(j<3?dsp.simple.level[j]:dsp.simple.reduction[j-3]):dsp.gr[j]));}
};
struct Face:Component,Timer,SettableTooltipClient{
 Module& m;bool capturingScope=false;int k,bank=0,edit=-1,drag=-1,second=-1,last=-1;double lastY=0;
 std::vector<Spec> sp;V v{};
 struct Control{Label label;ResetSlider knob;ResetChoice menu;std::unique_ptr<Bound<Tree::SliderAttachment>> sa;std::unique_ptr<Bound<Tree::ComboBoxAttachment>> ca;};
 std::vector<std::unique_ptr<Control>> controls;
 std::unique_ptr<juce::ParameterAttachment> driveMode;
 // New instances start dry. Browsing modes, host automation,
 // editor refresh and state recall must never write back to Drive or Mix.
 void selectDriveMode(int index){
  if(k!=3||index<0||index>=13)return;
  one(2,index);edit=-1;values();repaint();
 }
 ResetChoice analyser;TextButton tabs[3],ab[2],prev{"<"},next{">"};Colour accent{0xff84ceff};
 Rectangle<int> graph,shaper;
 RangedAudioParameter* param(int i){return m.st.tree.getParameter(m.st.pre+key(k,i));}
 void values(){for(int i=0;i<int(sp.size());i++)v[i]=param(i)->convertFrom0to1(param(i)->getValue());}
 void set(int i,double x){auto* p=param(i);p->setValueNotifyingHost(p->convertTo0to1(float(clip(x,sp[i].a,sp[i].b))));}
 void one(int i,double x){param(i)->beginChangeGesture();set(i,x);param(i)->endChangeGesture();}
 TextButton rhythmButtons[5];
 void chooseRhythm(int n){
  const auto& preset=gates[n];
  for(int i=0;i<64;i++)one(10+i,gateLevel(n,i));
  one(3,2);one(4,0);one(5,preset.curve);one(6,preset.depth);one(7,preset.smooth);one(2,20);
  values();markRhythm();repaint();
 }
 void markRhythm(){
  for(int n=0;n<5;n++){
   bool match=v[2]==20;
   for(int i=0;match&&i<64;i++)match=std::abs(v[10+i]-gateLevel(n,i))<.51;
   rhythmButtons[n].setToggleState(match,dontSendNotification);
  }
 }
 void steepCut(int n,bool bass){
  one(n+2,.7071);one(n+4,7);one(149+(n-2)/7,1);
  one(n+3,bass?4:3);one(n+5,0);one(n+1,0);values();syncEq();repaint();
 }
 #include "Spectrum.inc"
 #include "Studio.inc"
 #include "Focus.inc"
 int height()const{if(k>=9)return k==14?286:(k==9||k==10?258:174);return k==6?410:k==7?374:175;}
 explicit Face(Module& unit,int type):m(unit),k(type),sp(specs(k)){
 if(k==3)accent=Colour(0xffff893f);if(k==4)accent=Colour(0xff74d4da);
 for(int i=0;i<int(sp.size());i++){
 auto& c=*controls.emplace_back(std::make_unique<Control>());auto id=m.st.pre+key(k,i);
 addChildComponent(c.label);c.label.setJustificationType(Justification::centred);
 if(sp[i].menu.empty()){
 addChildComponent(c.knob);c.knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);c.knob.setTextBoxStyle(Slider::TextBoxBelow,false,74,18);
 c.knob.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);c.knob.setColour(Slider::trackColourId,accent);
 c.sa=std::make_unique<Bound<Tree::SliderAttachment>>(m.st.tree,id,c.knob);c.knob.setNumDecimalPlacesToDisplay(2);
 }else{addChildComponent(c.menu);c.menu.addItemList(StringArray::fromTokens(String(sp[i].menu),"|",""),1);
 if(k==3&&i==2){
  c.menu.parameter=param(2);c.menu.customReset=[this]{selectDriveMode(0);};
  driveMode=std::make_unique<juce::ParameterAttachment>(*param(2),[this](float value){
   controls[2]->menu.setSelectedItemIndex(roundToInt(value),dontSendNotification);
  });
  driveMode->sendInitialUpdate();
  c.menu.onChange=[this]{selectDriveMode(controls[2]->menu.getSelectedItemIndex());};
 }else c.ca=std::make_unique<Bound<Tree::ComboBoxAttachment>>(m.st.tree,id,c.menu);}}
 values();place(0,900,1,84,49,"Bypass");place(1,901,53,82,108,"Level dB");controls[1]->knob.setSliderStyle(Slider::LinearVertical);
 if(k>=9){
 int count=k==14?10:int(sp.size());
 for(int i=2;i<count;i++){int j=i-2;place(i,20+(j%8)*(k==14?121:109),11+(j/8)*120,k==14?114:102,110,String(sp[i].name));}
 if(k==14){
  graph={26,159,946,102};
  for(int n=0;n<5;n++){
   auto& b=rhythmButtons[n];addAndMakeVisible(b);b.setBounds(26+190*n,119,185,30);
   b.setButtonText(gates[n].name);b.setTooltip("Load an editable one-bar rhythm. Replaces the custom drawing. Mix and bass protection stay unchanged.");
   b.setColour(TextButton::buttonOnColourId,Colour(0xff79caff));b.setColour(TextButton::textColourOnId,Colour(0xff101923));
   b.onClick=[this,n]{chooseRhythm(n);};
  }
  markRhythm();
 }
 }
 if(k==3){
 place(2,48,10,149,54,"Distortion");place(3,48,83,149,54,"Filter");
 addAndMakeVisible(prev);addAndMakeVisible(next);prev.setBounds(19,34,28,28);next.setBounds(198,34,28,28);
 prev.onClick=[this]{selectDriveMode((controls[2]->menu.getSelectedItemIndex()+12)%13);};next.onClick=[this]{selectDriveMode((controls[2]->menu.getSelectedItemIndex()+1)%13);};
 graph={228,15,230,87};place(6,228,105,230,65,"LP      BP      HP");controls[6]->knob.setSliderStyle(Slider::LinearHorizontal);
 place(4,462,12,82,109,"Freq");place(9,468,122,147,46,"Key track");place(5,543,12,82,109,"Q");place(7,815,23,83,125,"Drive");place(8,901,23,83,125,"Mix");
 shaper={635,7,172,127};for(int j=0;j<2;j++){addChildComponent(ab[j]);ab[j].setBounds(638+85*j,139,80,26);ab[j].onClick=[this,j]{edit=edit==j?-1:j;};}}
 if(k==6)setupEq();
 if(k==7)setupFocus();
 studioLayout();
 if(k==13){place(2,25,40,130,55,"Colour");place(3,166,12,117,140,"Amount");graph={302,18,281,134};}
 setScopeCapture(true);startTimerHz(k==6||k==7?50:24);}
 // A single destructor releases both the active plot gesture and scope subscriber.
 ~Face() override{stopTimer();finishGesture();setScopeCapture(false);}
 void setScopeCapture(bool requested){
  const bool capture=requested&&Module::hasScope(k);
  if(capture==capturingScope)return;
  capturingScope=capture;if(capture)m.scopeViewers.fetch_add(1,std::memory_order_relaxed);else m.scopeViewers.fetch_sub(1,std::memory_order_relaxed);
 }
 void place(int i,int x,int y,int w,int h,String label){
 auto& c=*controls[i];if(k!=6){label=label.toUpperCase();c.label.setFont(Hardware::type(12,.045f,true));}int top=h<48?16:21;c.label.setText(label,dontSendNotification);c.label.setBounds(x,y,w,top);c.label.setVisible(true);
 if(c.sa){c.knob.setVisible(true);c.knob.setBounds(x,y+top,w,h-top);}
 else{c.menu.setVisible(true);c.menu.setBounds(x,y+top,w,std::min(28,h-top));}}
 #include "EqView.inc"
 Colour colour(int j){static const unsigned colours[]={0xfffa6395,0xffff9955,0xffffd45e,0xff8be272,0xff51dbca,0xff69c2ff,0xffac94ff};return Colour(colours[j]);}
 void timerCallback()override{
 setScopeCapture(isShowing());
 values();if(k==14)markRhythm();if(k==11||k==12)controls[2]->knob.setEnabled(v[9]==0);if(k==7)refreshSwitches();if(k==9){controls[2]->knob.setEnabled(!v[4]);controls[3]->knob.setEnabled(!v[5]);}if(k==11||k==12)controls[2]->knob.setEnabled(!v[9]);if(k==3){for(int j=0;j<2;j++){ab[j].setVisible(v[2]>=11);ab[j].setButtonText(edit==j?"Done":j?"Edit B":"Edit A");}if(v[2]<11)edit=-1;}
 if(k==6)syncEq();if((k==7||k==6)&&overlay.getSelectedId()!=1)analyse();if(k==13)analyse();
 repaint();}
 float fx(double hz){return float(graph.getX()+graph.getWidth()*std::log10(hz/20)/3);}
 double hz(int x){return 20*std::pow(1000.,clip(double(x-graph.getX())/graph.getWidth()));}
 float gy(double d){return float(graph.getCentreY()-d*graph.getHeight()/40);}
 double levelAt(int y){return clip((graph.getCentreY()-y)*40./graph.getHeight(),-18,18);}
 void paint(Graphics& g)override{
 Hardware::panel(g,0,0,getWidth(),getHeight(),0xff292c30,0xff181a1d);g.setColour(accent);
 if(k==4||k==5)stereoScope(g);if(k==11||k==12)modulation(g);
 if(k==3){scopeFrame(g,shaper.getX(),shaper.getY(),shaper.getWidth(),shaper.getHeight());g.setColour(Colour(0xff424247));g.drawHorizontalLine(shaper.getCentreY(),shaper.getX(),shaper.getRight());g.drawVerticalLine(shaper.getCentreX(),shaper.getY(),shaper.getBottom());
 Path path;for(int i=0;i<=170;i++){double x=i/85.-1,y=edit<0?shape(v,x):curve(v,v[2]==11?(x+1)*.5:x,edit,v[2]==11);
 float yy=float(shaper.getCentreY()-60*clip(v[2]==11&&edit>=0?2*y-1:y,-1.,1.));if(i)path.lineTo(636+i,yy);else path.startNewSubPath(636,yy);}
 g.setColour(accent.withAlpha(.17f));g.strokePath(path,PathStrokeType(6));g.setColour(accent);g.strokePath(path,PathStrokeType(2));if(v[2]==8)g.drawText("Sample hold",shaper,Justification::centred);}
 if(k==7)paintFocus(g);
 if(k==9||k==10||k==13)paintTime(g);
 if(k==14){
 g.setColour(Colour(0xff121417));g.fillRoundedRectangle(graph.toFloat(),5);
 Path line;for(int i=0;i<graph.getWidth();i++){
 double t=double(i)/graph.getWidth(),gain=1-(1-gateShape(v,t))*v[6]*v[9]*.0001;
 float x=graph.getX()+i,y=float(graph.getBottom()-6-gain*(graph.getHeight()-12));
 if(i)line.lineTo(x,y);else line.startNewSubPath(x,y);
 }
 Path area(line);area.lineTo(graph.getRight(),graph.getBottom());area.lineTo(graph.getX(),graph.getBottom());area.closeSubPath();g.setGradientFill(ColourGradient(Colour(0x9978d6ff),0,graph.getY(),Colour(0x19496bea),0,graph.getBottom(),false));g.fillPath(area);g.setColour(Colour(0x55a9c7e9));for(int i=1;i<16;i++)g.drawVerticalLine(graph.getX()+i*graph.getWidth()/16,graph.getY(),graph.getBottom());
 g.setColour(Colour(0xff91eaff));g.strokePath(line,PathStrokeType(2));
 g.setColour(Colours::white);g.drawVerticalLine(graph.getX()+int(m.position.load()*graph.getWidth()),graph.getY(),graph.getBottom());
 g.drawText("Drag to draw   /   Envelope before smoothing and bass protection",26,263,900,21,Justification::centredLeft);return;}
 if(k==13){Graphics::ScopedSaveState save(g);g.reduceClipRegion(graph);g.setColour(Colour(0xff0d1014));g.fillRect(graph);drawSpectrum(g,m.sr.load());g.setColour(Colours::white);g.setFont(Hardware::type(12,.08f,true));g.drawText("OUTPUT SPECTRUM",314,23,240,20,Justification::centredLeft);return;}
 if(k==6)eqFrame(g);if(graph.isEmpty())return;
 Graphics::ScopedSaveState save(g);g.reduceClipRegion(graph);g.setColour(Colour(0xff111316));g.fillRect(graph);double sr=m.sr.load();
 if((k==7||k==6)&&overlay.getSelectedId()!=1)drawSpectrum(g,sr);
 if(k==6){g.setColour(Colour(0x30ffffff));for(int d:{-12,-6,6,12})g.drawHorizontalLine(int(gy(d)),graph.getX(),graph.getRight());}
 for(int f:{50,100,200,500,1000,2000,5000,10000}){if(k==3&&f!=100&&f!=1000&&f!=10000)continue;int x=roundToInt(fx(f));g.setColour(Colour(0x32ffffff));g.drawVerticalLine(x,graph.getY(),graph.getBottom());g.setColour(Colour(0xffdae2ef));g.drawText(f>=1000?String(f/1000)+"k":String(f),x-18,graph.getBottom()-19,36,18,Justification::centred);}

 g.setColour(Colours::grey);g.drawHorizontalLine(graph.getCentreY(),graph.getX(),graph.getRight());Path path;EqCascade curves[7];
 if(k==6)for(int j=0;j<7;j++)curves[j].tune(v,7*bank+j,sr);
 if(k==6)for(int j=0;j<7;j++){
 int n=2+49*bank+7*j;if(v[n+5]||(v[n+3]<3&&std::abs(v[n+1])<.001))continue;
 auto& filter=curves[j];
 Path bandCurve;for(int x=graph.getX();x<graph.getRight();x++){
 float y=gy(20*std::log10(filter.mag(hz(x),sr)+1e-10));
 if(x==graph.getX())bandCurve.startNewSubPath(x,y);else bandCurve.lineTo(x,y);}
 g.setColour(colour(j).withAlpha(active==j?.92f:.61f));g.strokePath(bandCurve,PathStrokeType(active==j?1.6f:1.1f));
 }
 for(int x=graph.getX();x<graph.getRight();x++){double f=hz(x),mag=1;
 if(k==6)for(int j=0;j<7;j++){int i=2+49*bank+7*j;if(!v[i+5])mag*=curves[j].mag(f,sr);}
 if(k==3){double u=v[6]*.02;auto a=co(3,v[4],0,v[5],sr);a.l=clip(1-u);a.m=1-std::abs(u-1);a.h=clip(u-1);mag=v[3]?a.mag(f,sr):1;}
 if(k==7)mag=multiResponse(f,sr);
 float y=gy(20*std::log10(mag+1e-10));if(x==graph.getX())path.startNewSubPath(float(x),y);else path.lineTo(float(x),y);}
 g.setColour(k==6?Colours::white:accent);g.strokePath(path,PathStrokeType(1.9f));
 if(k==3)g.fillEllipse(fx(v[4])-4,gy(10*std::log10(v[5]))-4,8,8);
 if(k==7){if(selected>=1&&selected<=4){float lo=selected==1?graph.getX():fx(v[selected]),hi=selected==4?graph.getRight():fx(v[selected+1]);if(hi>lo){g.setColour(Colour(0x1480cfff));g.fillRect(lo,float(graph.getY()),hi-lo,float(graph.getHeight()));}}g.setColour(accent);for(int i=2;i<5;i++)g.drawVerticalLine(roundToInt(fx(v[i])),graph.getY(),graph.getBottom());for(int i:{14,74})g.fillEllipse(fx(v[i+9])-6,gy(v[i])-6,12,12);}
 if(k==6)for(int j=0;j<7;j++){int i=2+bank*49+j*7;int x=roundToInt(fx(v[i])),y=roundToInt(nodeY(i));if(active==j){g.setColour(Colours::white);g.drawEllipse(x-13,y-13,26,26,1.5f);}g.setColour(v[i+5]?Colours::grey:colour(j));g.fillEllipse(float(x-10),float(y-10),20,20);g.setColour(Colours::black);g.drawText(String(j+1),x-10,y-10,20,20,Justification::centred);}
 }
 int nearest(int x,int y){int best=2+bank*49;double dist=1e10;for(int i=best,end=best+49;i<end;i+=7){double d=std::hypot(fx(v[i])-x,nodeY(i)-y);if(d<dist){dist=d;best=i;}}return best;}
 void mouseDoubleClick(const MouseEvent& e)override{if(k==6&&graph.contains(e.getPosition())){int n=nearest(e.x,e.y);one(149+(n-2)/7,0);for(int j=0;j<7;j++)one(n+j,sp[n+j].d);}}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{
 if(k==6&&graph.contains(e.getPosition())){int i=nearest(e.x,e.y)+2;choose((i-4)%49/7);one(i,v[i]*std::exp(w.deltaY*2));}else Component::mouseWheelMove(e,w);}
 void gateDraw(const MouseEvent& e){
 int j=std::clamp((e.x-graph.getX())*64/graph.getWidth(),0,63);
 double y=100*clip(double(graph.getBottom()-6-e.y)/(graph.getHeight()-12));
 if(last>=0&&last!=j)for(int i=std::min(j,last)+1;i<std::max(j,last);i++)one(10+i,lastY+(y-lastY)*(i-last)/(j-last));
 one(10+j,y);last=j;lastY=y;}
 void mouseDown(const MouseEvent& e)override{if(beginTimeTap(e))return;if(beginPlot(e.getPosition(),e.mods.isPopupMenu()))return;
 if(e.mods.isPopupMenu()){
  if(k==3&&shaper.contains(e.getPosition())){
   if(edit<0)resetMenu(*this,{param(7)});
   else{std::vector<RangedAudioParameter*> ps;for(int i=0;i<33;i++)ps.push_back(param(10+33*edit+i));resetMenu(*this,ps,"Reset this curve");}
   return;
  }
  if(k==3&&graph.contains(e.getPosition())){resetMenu(*this,{param(4),param(5)},"Reset frequency and Q");return;}
  if(k==14&&graph.contains(e.getPosition())){std::vector<RangedAudioParameter*> ps{param(2)};for(int i=10;i<74;i++)ps.push_back(param(i));resetMenu(*this,ps,"Reset gate pattern");return;}
 }
 if(k==14&&graph.contains(e.getPosition())){values();if(v[2]!=20){for(int i=0;i<64;i++)one(10+i,100*patternPoint(int(v[2]),i));one(2,20);}last=-1;gateDraw(e);return;}
 if(k==3&&shaper.contains(e.getPosition())){if(edit>=0){last=-1;drawPoint(e);return;}drag=7;lastY=e.y;}
 else if(graph.contains(e.getPosition())){
 if(k==3){drag=4;second=5;}
 if(k==6){int n=nearest(e.x,e.y);choose((n-2)%49/7);if(e.mods.isPopupMenu()){
 PopupMenu menu;menu.addItem(1,"Bypass",true,v[n+5]>.5);menu.addItem(2,"Solo",true,v[n+6]>.5);menu.addItem(3,"Reset band");menu.addSeparator();menu.addItem(4,"Steep bass cut (96 dB/oct)");menu.addItem(5,"Steep treble cut (96 dB/oct)");menu.addItem(6,"Flat cutoff (Butterworth)",true,v[149+(n-2)/7]>.5);menu.addSeparator();
 auto types=StringArray::fromTokens(String(sp[n+3].menu),"|","");for(int i=0;i<types.size();i++)menu.addItem(10+i,types[i],true,v[n+3]==i);
 Component::SafePointer<Face> self(this);menu.showMenuAsync(PopupMenu::Options(),[self,n](int id){if(!self||!id)return;if(id==4||id==5)self->steepCut(n,id==4);else if(id==6){int i=149+(n-2)/7;self->one(i,1-self->param(i)->getValue());}else if(id>=10)self->one(n+3,id-10);else if(id==3){self->one(149+(n-2)/7,0);for(int j=0;j<7;j++)self->one(n+j,self->sp[n+j].d);}else{int i=n+4+id;double value=1-self->v[i];if(id==2)for(int j=8;j<149;j+=7)self->one(j,0);self->one(i,value);}});return;}
 drag=n;second=n+1;if(isCut(n)){second=n+4;cutStart=v[second];cutHz=v[n];}}
 if(k==7){
 for(int i:{14,74})if(std::hypot(fx(v[i+9])-e.x,gy(v[i])-e.y)<15){selected=i==14?0:5;page=0;focusLayout();drag=i+9;second=i;break;}
 if(drag<0){int nearestSplit=2;for(int i:{3,4})if(std::abs(fx(v[i])-e.x)<std::abs(fx(v[nearestSplit])-e.x))nearestSplit=i;
 if(std::abs(fx(v[nearestSplit])-e.x)>8){double f=hz(e.x);selected=1+(f>v[2])+(f>v[3])+(f>v[4]);page=0;focusLayout();return;}drag=nearestSplit;}
 }}
 if(drag>=0&&e.mods.isPopupMenu()){std::vector<RangedAudioParameter*> ps{param(drag)};if(second>=0)ps.push_back(param(second));drag=second=-1;resetMenu(*this,ps);return;}
 if(drag>=0){param(drag)->beginChangeGesture();if(second>=0)param(second)->beginChangeGesture();mouseDrag(e);}}
 void drawPoint(const MouseEvent& e){
 int n=10+edit*33,j=(v[2]==11?16:0)+roundToInt((v[2]==11?16:32)*clip((e.x-shaper.getX())/172.));double y=clip((shaper.getCentreY()-e.y)/60.,-1,1);if(v[2]==11)y=(y+1)*.5;
 if(last>=0&&j!=last)for(int i=std::min(j,last)+1;i<std::max(j,last);i++)one(n+i,lastY+(y-lastY)*(i-last)/(j-last));
 one(n+j,y);lastY=y;last=j;}
 void mouseDrag(const MouseEvent& e)override{if(timeChannel>=0){dragTimeTap(e);return;}if(plotGesture){adjustPlot(e.getDistanceFromDragStartX(),e.getDistanceFromDragStartY(),e.mods.isShiftDown());return;}if(k==14&&last>=0){gateDraw(e);return;}
 if(k==3&&edit>=0&&last>=0){drawPoint(e);return;}if(drag<0)return;
 if(k==3&&drag==7){set(7,clip(param(7)->getValue()-float(e.y-lastY)*.006)*100);lastY=e.y;return;}
 if(k==6&&second==drag+4){
 set(drag,cutHz*std::pow(1000.,double(e.getDistanceFromDragStartX())/graph.getWidth()));
 set(second,std::round(cutStart-e.getDistanceFromDragStartY()/14.));return;}
 double f=hz(e.x);if(k==7&&drag<=4)f=clip(f,drag>2?v[drag-1]:20,drag<4?v[drag+1]:20000);
 set(drag,f);if(second>=0)set(second,k==3?std::pow(10.,levelAt(e.y)/10):levelAt(e.y));}
 void mouseUp(const MouseEvent&)override{finishGesture();}
};
}
