// Each page reuses the original parameter attachments so switching never edits audio.
TextButton bands[6],pages[4];ResetButton switches[6][2];
void refreshSwitches(){
 for(int j=0;j<6;j++)for(int a=0;a<2;a++)switches[j][a].setToggleState(param(14+j*12+5+a)->getValue()>.5f,dontSendNotification);
}
int selected=1,page=0;
void focusLayout(){
 for(int i=2;i<int(controls.size());i++){auto& c=*controls[i];c.label.setVisible(false);c.knob.setVisible(false);c.menu.setVisible(false);}
 for(int i=0;i<6;i++)bands[i].setToggleState(selected==i,dontSendNotification);
 for(int i=0;i<4;i++)pages[i].setToggleState(page==i,dontSendNotification);
 for(int j=0;j<6;j++)for(auto& b:switches[j])b.setVisible(page==0&&selected==j);refreshSwitches();
 int n=14+12*selected;
 auto row=[&](std::initializer_list<int> ids,StringArray names){
 int j=0,w=std::min(144,850/int(ids.size()));
 for(int id:ids){place(id,21+j*w,222,w-6,115,names[j]);++j;}
 };
 if(page==0){
 row({n+2,n+1,n+3,n+4,n},{"Threshold","Range","Attack","Release","Band gain"});

 controls[n+1]->knob.setTooltip("Negative range turns the band down. Positive range turns it up. Zero disables dynamic gain.");
 if(selected==0||selected==5){place(n+9,890,222,92,54,"Centre Hz");place(n+10,890,282,92,54,"Q");for(int i:{9,10})controls[n+i]->knob.setSliderStyle(Slider::LinearBar);}
 }else if(page==1)row({n+7,n+8,n+11},{"Key source","Detection","Listen to key"});
 else if(page==2)row({2,3,4,11},{"Low split Hz","Mid split Hz","High split Hz","Slope"});
 else row({6,7,8,9,10,13,5,12},{"Threshold trim","Range %","Attack %","Release %","Master gain","Knee dB","Auto release","Action"});
 repaint();
}
void setupFocus(){
 addAndMakeVisible(overlay);overlay.addItemList(StringArray{"Off","Spectrum","Heatmap","Both"},1);overlay.setBounds(877,12,105,28);
 displayLink=std::make_unique<Bound<Tree::ComboBoxAttachment>>(m.st.tree,m.st.pre+"mbView",overlay);
 for(int j=0;j<6;j++){
 int n=14+j*12;
 for(int a=0;a<5;a++)controls[n+a]->knob.setTextValueSuffix(a>=3?" ms":" dB");
 for(int a=0;a<2;a++){auto& b=switches[j][a];b.parameter=param(n+5+a);addChildComponent(b);b.setButtonText(a?"Bypass band":"Solo band");b.setBounds(741,241+a*42,130,32);
 b.onClick=[this,n,a]{int i=n+5+a;one(i,param(i)->getValue()>.5f?0:1);refreshSwitches();};}}
 graph={23,12,617,109};
 for(int j=0;j<6;j++){auto& b=bands[j];addAndMakeVisible(b);b.setButtonText(StringArray{"Float A","Low","Low mid","High mid","High","Float B"}[j]);b.setBounds(21+j*143,132,138,31);b.onClick=[this,j]{selected=j;if(page>1)page=0;focusLayout();};}
 for(int j=0;j<4;j++){auto& b=pages[j];addAndMakeVisible(b);b.setButtonText(StringArray{"Band","Sidechain","Crossovers","Global"}[j]);b.setBounds(661,10+j*29,204,27);b.onClick=[this,j]{page=j;focusLayout();};}
 focusLayout();
}
void paintFocus(Graphics& g){
 g.setFont(Hardware::type(12,.05f,true));g.setColour(Colour(0xffc4d6e8));g.drawText("DISPLAY",877,44,105,19,Justification::centred);
 for(int j=0;j<6;j++){float change=m.meter[j].load();int x=23+143*j;
 g.setColour(Colour(0xff151619));g.fillRoundedRectangle(float(x),169,133,5,2.5f);
 float w=65*clip(std::abs(change)/24);g.setColour(change>0?Colour(0xff78d2bc):accent);if(w>.01f)g.fillRoundedRectangle(x+66.f-(change<0?w:0),169,w,5,std::min(2.5f,w*.5f));
 g.setColour(Colour(0xffede2da));g.drawVerticalLine(x+66,168,175);
 int n=14+j*12;String read=v[n+6]?"Bypassed":String(change,1)+" dB";
 if(v[n+5])read+="  SOLO";if(v[n+11])read+="  KEY";
 g.drawText(read,x,178,133,20,Justification::centred);}
 g.setColour(Colour(0x33ffffff));g.drawHorizontalLine(207,22,980);
 g.setColour(Colour(0xffd7c5b0));g.setFont(Hardware::type(14.f,.02f));
 g.drawText(StringArray{"Select a band above. Negative range reduces its level. Positive range boosts it.","Choose what triggers this band. Turn off Listen to return to the mix.","Drag the three split lines in the graph or adjust their frequencies below.","These settings affect every band."}[page],25,343,950,24,Justification::centredLeft);
}
void paintTime(Graphics& g){
 int x=k==13?602:21,w=k==13?375:279,h=k==13?134:217;
 g.setColour(Colour(0xff0d1014));g.fillRoundedRectangle(x,18,w,h,6);
 g.setColour(Colour(0xffe8dfd0));g.setFont(Hardware::type(13,.09f,true));
 g.drawText(k==9?"REPEAT TIMING":k==10?"DECAY TARGET":"INPUT  /  OUTPUT",x+17,28,w-34,22,Justification::centredLeft);
 Colour teal(0xff82c7bc);
 if(k==13){
 unsigned end=m.head.load();
 for(int j=0;j<2;j++){float peak=0;for(unsigned i=0;i<2048;i++)for(int c=0;c<2;c++)peak=std::max(peak,std::abs(m.ring[j*2+c][(end-2048+i)%8192].load()));
 double d=20*std::log10(peak+1e-9);int y=72+j*43;g.setColour(j?teal:accent);g.drawText(j?"OUT":"IN",x+17,y-10,52,20,Justification::centredLeft);
 Hardware::meter(g,x+65,y-4,214,8,float((d+60)/60),j?teal:accent);
 g.setColour(Colours::white);g.drawText(d< -90?"--":String(d,1)+" dB",x+281,y-10,78,20,Justification::centredRight);}return;}
 g.setColour(Colour(0xff24282d));for(int i=0;i<=6;i++)g.drawVerticalLine(41+39*i,62,194);
 if(k==9){
 double ms[2];for(int c=0;c<2;c++)ms[c]=v[4+c]?60000*beats(int(v[4+c]))/std::max(1.f,m.tempo.load()):v[2+c];
 double span=4.2*std::max(ms[0],ms[1]);
 for(int c=0;c<2;c++){int y=113+c*74;g.setColour(c?teal:accent);g.drawText(String(c?"R   ":"L   ")+String(ms[c],1)+" ms",39,y-62,220,20,Justification::centredLeft);
 double t=0,a=1;for(int i=0;i<32&&a>.012;i++){t+=ms[v[7]?(c+i)%2:c];if(t>span)break;float px=41+234*t/span;g.fillRoundedRectangle(px-1,y-36*a,2,36*a,1);g.fillEllipse(px-3,y-36*a-3,6,6);a*=v[6]*.01;}}
 g.setColour(Colours::lightgrey);g.drawText(String(v[7]?"Ping pong":"Stereo")+"     /     "+String(span*.001,2)+" s",39,201,240,22,Justification::centredLeft);
 }else{
 double pre=v[3]*.001,decay=v[4];Path curve;curve.startNewSubPath(41,192);
 for(int i=0;i<=234;i++){double t=(pre+decay)*i/234.;float y=t<pre?192:float(192-125*std::pow(.001,(t-pre)/decay));curve.lineTo(41+i,y);}
 Path fill(curve);fill.lineTo(275,192);fill.closeSubPath();g.setGradientFill(ColourGradient(Colour(0x996dc7ff),0,67,Colour(0x225b63d3),0,192,false));g.fillPath(fill);g.setColour(teal);g.strokePath(curve,PathStrokeType(2));g.setColour(Colours::lightgrey);
 g.drawText(String(v[3],0)+" ms pre-delay     /     "+String(decay,2)+" s",39,201,245,22,Justification::centredLeft);}
}
