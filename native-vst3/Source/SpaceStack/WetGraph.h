#pragma once
// Shared return EQ editor. All edits go through host parameters.
struct WetGraph:Component,private Timer{
 RangedAudioParameter* p[10]{}; double v[10]{},origin=0,originalParam=0,start=0,rate=48000;
 int drag=-1,selected=1; TextButton reset{"Flat"};
 ComboBox overlay,source;
 std::unique_ptr<Tree::ComboBoxAttachment> viewLink,sourceLink;
 WetTap* tap=nullptr;bool watching=false;
 Rectangle<int> graph;
 double hz(int px){return 20*std::pow(1000.,double(px-graph.getX())/graph.getWidth());}
 #include "SharedSpectrum.inc"
 void watch(bool on){
  if(!tap||watching==on)return;
  tap->viewers.fetch_add(on?1:-1);watching=on;lastMode=-1;
 }
 void visibilityChanged()override{watch(isVisible()&&overlay.getSelectedId()>1);}
 void init(Component& owner,State& st,WetTap& buffer){
  tap=&buffer;
  addAndMakeVisible(overlay);addAndMakeVisible(source);
  overlay.addItemList(StringArray{"Off","Spectrum","Heatmap","Heatmap + spectrum"},1);
  source.addItemList(StringArray{"Pre EQ","Post EQ"},1);
  viewLink=std::make_unique<Tree::ComboBoxAttachment>(st.tree,st.pre+"wetView",overlay);
  sourceLink=std::make_unique<Tree::ComboBoxAttachment>(st.tree,st.pre+"wetSource",source);
  overlay.onChange=[this]{visibilityChanged();refresh();};
  source.onChange=[this]{refresh();};
  owner.addChildComponent(*this);addAndMakeVisible(reset);
  reset.onClick=[this]{for(auto* q:p){q->beginChangeGesture();q->setValueNotifyingHost(q->getDefaultValue());q->endChangeGesture();}refresh();};
  setOpaque(true);startTimerHz(25);
 }
 void resized()override{graph={42,34,getWidth()-68,getHeight()-62};overlay.setBounds(getWidth()-404,5,188,25);source.setBounds(getWidth()-210,5,126,25);reset.setBounds(getWidth()-77,5,66,25);}
 void refresh(){if(tap){rate=tap->rate.load();if(overlay.getSelectedId()>1)analyseBuffer(*tap,source.getSelectedId()==1?0:2,0);}for(int i=0;i<10;i++)v[i]=p[i]->convertFrom0to1(p[i]->getValue());repaint();}
 void timerCallback()override{watch(isShowing()&&overlay.getSelectedId()>1);if(isShowing())refresh();}
 float x(double f)const{return 42+(getWidth()-68)*std::log10(f/20)/3;}
 float y(double d)const{return 34+(getHeight()-62)*(18-d)/36;}
 double frequency(int i)const{return v[7+i]>0?std::max(20.,v[7+i]):i==0?v[3]:i==2?v[4]:std::sqrt(v[3]*v[4]);}
 Point<float> pt(int i)const{
  if(i>=3)return {x(v[i]),i<5?39.f:float(getHeight()-14)};
  double f=frequency(i);
  return {x(f),y(v[i])};
 }
 String title(int i)const{return StringArray{"Bass","Mid","Treble","Bass edge","Treble edge","Low cut","High cut"}[i];}
 void paint(Graphics& g)override{
  g.fillAll(Colour(0xff10151b));g.setFont(Hardware::type(13.f,.02f));g.setColour(Colour(0xffe4edf6));
  bool off=(selected==5&&v[5]<=20.01)||(selected==6&&v[6]>=19999.9);
  g.drawText("WET EQ     "+title(selected)+"   "+(selected<3?String(frequency(selected),0)+" Hz   ":String())+(off?String("Off"):String(v[selected],selected<3?1:0)+(selected<3?" dB":" Hz")),14,6,270,22,Justification::centredLeft);
  g.drawText("Drag for Hz and dB     Shift: fine",251,6,getWidth()-660,22,Justification::centredLeft);
  if(overlay.getSelectedId()>1)drawSpectrum(g,rate);
  for(int d:{-12,0,12}){g.setColour(Colour(0xff92a4b6));g.drawText(String(d),1,int(y(d))-8,32,16,Justification::centredRight);g.setColour(Colour(d?0x244c7997:0x7093b7ca));g.drawHorizontalLine(int(y(d)),42,x(20000));}
  for(int f:{50,100,200,500,1000,2000,5000,10000}){
   g.setColour(Colour(0x354d7589));g.drawVerticalLine(int(x(f)),34,getHeight()-28);
   g.setColour(Colour(0xff99acbd));g.drawText(f>=1000?String(f/1000)+"k":String(f),int(x(f))-20,getHeight()-25,40,20,Justification::centred);}
  Path curve;
  for(int i=0;i<=getWidth()-68;i++){
   double f=20*std::pow(1000.,double(i)/(getWidth()-68));
   float h=y(std::clamp(20*std::log10(ReturnEQ::response(f,rate,v,v+7)+1e-12),-18.,18.));
   if(i)curve.lineTo(42.f+i,h);else curve.startNewSubPath(42,h);}
  g.setColour(Colour(0xff9de5ff));g.strokePath(curve,PathStrokeType(2));
  for(int i=6;i>=0;i--){auto a=pt(i);g.setColour(Colour(i==0?0xffffa56b:i==1?0xff81e1c0:i==2?0xffbb9cff:0xff9de5ff));
   if(i<3)g.fillEllipse(a.x-10,a.y-10,20,20);else g.fillRoundedRectangle(a.x-15,a.y-9,30,18,4);
   g.setColour(Colour(0xff10151b));g.drawText(StringArray{"L","M","H","<>","<>","HP","LP"}[i],int(a.x)-15,int(a.y)-10,30,20,Justification::centred);}
 }
 void mouseDown(const MouseEvent& e)override{
  finish();refresh();float best=20;int hit=-1;
  for(int i=0;i<7;i++){float d=pt(i).getDistanceFrom(e.position);if(d<best){best=d;hit=i;}}
  if(hit<0)return;selected=hit;
  if(e.mods.isPopupMenu()){if(hit<3)resetMenu(*this,{p[hit],p[7+hit]},"Reset frequency and gain");else resetMenu(*this,{p[hit]});return;}
  drag=hit;if(hit<3){origin=frequency(hit);originalParam=v[7+hit];p[7+hit]->beginChangeGesture();}start=v[hit];p[hit]->beginChangeGesture();
 }
 void mouseDrag(const MouseEvent& e)override{
  if(drag<0)return;auto* q=p[drag];double scale=e.mods.isShiftDown()?.2:1;
  if(drag<3){
   int dx=e.getDistanceFromDragStartX();
   auto* f=p[7+drag];double value=dx?std::clamp(origin*std::pow(1000.,scale*dx/graph.getWidth()),20.,20000.):originalParam;
   float norm=f->convertTo0to1(float(value));if(norm!=f->getValue())f->setValueNotifyingHost(norm);
  }
  double a=drag<3?start-scale*36*e.getDistanceFromDragStartY()/(getHeight()-62):start*std::pow(1000.,scale*e.getDistanceFromDragStartX()/(getWidth()-68));
  auto range=q->getNormalisableRange();q->setValueNotifyingHost(q->convertTo0to1(jlimit(range.start,range.end,float(a))));refresh();
 }
 void finish(){if(drag>=0&&drag<3)p[7+drag]->endChangeGesture();if(drag>=0)p[drag]->endChangeGesture();drag=-1;}
 void mouseUp(const MouseEvent&)override{finish();}
 ~WetGraph()override{stopTimer();watch(false);finish();}
};
