// Drag either channel's echo marker without changing the other channel.
int timeChannel=-1,timeRepeat=1;double timeOriginX=0,timeSpan=0,timeStart[2]{};bool timeSync=false;
double echoMs(int c)const{return v[4+c]?60000*beats(int(v[4+c]))/std::max(1.f,m.tempo.load()):v[2+c];}
double echoSpan()const{if(timeChannel>=0)return timeSpan;double bar=240000./std::max(1.f,m.tempo.load());return std::max(2*bar,std::ceil(4.2*std::max(echoMs(0),echoMs(1))/bar)*bar);}
Point<float> echoPoint(int c,int repeat=1)const{
 double a=echoMs(0),b=echoMs(1),ms=v[7]?a+(repeat-1)*(a+b)+(c?b:0):repeat*echoMs(c);
 double amplitude=std::pow(v[6]*.01,(v[7]?2:1)*(repeat-1));
 return {float(41+234*ms/echoSpan()),float(113+c*74-36*amplitude)};
}
bool beginTimeTap(const MouseEvent& e){
 if(k!=9||e.mods.isPopupMenu())return false;values();int channel=-1,repeat=1;float nearest=10;
 for(int c=0;c<2;c++)for(int n=1;n<=8;n++){auto point=echoPoint(c,n);if(point.x>280)continue;float d=point.getDistanceFrom(e.position);if(d<nearest){nearest=d;channel=c;repeat=n;}}
 if(channel<0)return false;
 timeSpan=echoSpan();timeOriginX=echoPoint(channel,repeat).x;timeStart[0]=echoMs(0);timeStart[1]=echoMs(1);timeSync=v[4+channel]>0;timeChannel=channel;timeRepeat=repeat;
 for(int i=2;i<=5;i++)param(i)->beginChangeGesture();setMouseCursor(MouseCursor::LeftRightResizeCursor);return true;
}
void dragTimeTap(const MouseEvent& e){
 double px=timeOriginX+e.getDistanceFromDragStartX()*(e.mods.isShiftDown()?.1:1.);
 double target=clip(((px-41)/234*timeSpan-(v[7]?(timeRepeat-1+timeChannel)*timeStart[1-timeChannel]:0))/timeRepeat,1.,3000.);
 if(timeSync&&!e.mods.isAltDown()){int pick=1;double distance=1e30;for(int i=1;i<=12;i++){double delta=std::abs(60000*beats(i)/std::max(1.f,m.tempo.load())-target);if(delta<distance){distance=delta;pick=i;}}set(4+timeChannel,pick);}
 else {set(4+timeChannel,0);set(2+timeChannel,target);}
 values();repaint();
}
void finishTimeTap(){if(timeChannel<0)return;for(int i=2;i<=5;i++)param(i)->endChangeGesture();timeChannel=-1;setMouseCursor(MouseCursor::NormalCursor);}
TextButton primary{"Main"},detail{"Tone & motion"};
WetGraph wetGraph;TextButton wetTab{"Wet EQ"};
bool fine=false;
void timePage(bool more){
 wetGraph.setVisible(false);wetTab.setToggleState(false,dontSendNotification);fine=more;primary.setToggleState(!more,dontSendNotification);detail.setToggleState(more,dontSendNotification);
 for(int i=2;i<int(controls.size());i++){auto& c=*controls[i];c.label.setVisible(false);c.knob.setVisible(false);c.menu.setVisible(false);}
 auto put=[&](int i,int col,int y,int w,int h,String title){place(i,col,y,w,h,title);};
 if(k==9){
 put(4,359,58,135,50,"Left sync");put(5,504,58,135,50,"Right sync");put(7,649,58,135,50,"Ping pong");
 if(!more){put(2,357,112,137,114,"Left ms");put(3,502,112,137,114,"Right ms");put(6,647,112,137,114,"Feedback %");}
 else{
  put(23,355,114,150,50,"Character");
  put(24,510,114,80,111,"Ducking");
  put(25,592,114,80,111,"Diffusion");
  put(10,674,114,78,111,"Width");
  put(12,755,114,78,111,"Saturation");
 }
 put(11,838,102,124,125,"Mix %");
 }else{
 put(2,840,54,122,50,"Space");put(14,840,113,122,116,"Mix %");
 int mainIds[]={3,4,5,6,7},extraIds[]={25,16,17,8,9,10,11};
 for(int j=0;j<(more?7:5);j++){int i=more?extraIds[j]:mainIds[j];int w=more?71:95;put(i,334+j*w,86,w-2,131,String(sp[i].name));}
 }
 repaint();
}
void studioLayout(){
 if(k==9)setTooltip("Drag the L/R repeat dots horizontally to set each time. Synced dots snap to straight, dotted and triplet beats; Alt uses milliseconds. Shift: fine. Empty space adjusts feedback.");
 if(k==10)setTooltip("Drag horizontally for pre-delay and vertically for decay. Hold Shift for fine changes.");
 if(k==11||k==12)setTooltip("Drag vertically for depth and horizontally for stereo phase. Hold Shift for fine changes.");

 if(k==9||k==10){
 addAndMakeVisible(primary);addAndMakeVisible(detail);primary.setBounds(350,15,178,30);detail.setBounds(534,15,218,30);
 detail.setButtonText(k==9?"Tone & width":"Tone & motion");
 addAndMakeVisible(wetTab);wetTab.setBounds(760,15,172,30);
 for(int j=0;j<10;j++)wetGraph.p[j]=param((k==9?13:15)+j);
 wetGraph.init(*this,m.st,m.wetTap);wetGraph.setBounds(18,50,965,190);
 wetTab.onClick=[this]{primary.setToggleState(false,dontSendNotification);detail.setToggleState(false,dontSendNotification);wetTab.setToggleState(true,dontSendNotification);wetGraph.rate=m.sr.load();wetGraph.refresh();wetGraph.setVisible(true);wetGraph.toFront(false);};
 primary.onClick=[this]{timePage(false);};detail.onClick=[this]{timePage(true);};timePage(false);
 }
 if(k==4){
 place(3,343,39,108,52,"Voices");place(5,343,98,108,52,"Retrigger");
 for(int j=0;j<3;j++)place(2+2*j,457+j*103,39,100,116,StringArray{"Rate Hz","Detune","Flux mix"}[j]);
 place(7,781,39,98,116,"Size");place(8,882,39,98,116,"Space mix");
 }
 if(k==5){
 for(int j=0;j<2;j++)place(2+j,322,21+j*62,94,52,j?"Invert R":"Invert L");
 place(6,427,21,98,52,"Mono bass");place(7,427,80,98,82,"Split Hz");
 int ids[]={4,5,8,9,10};for(int j=0;j<5;j++)place(ids[j],533+j*90,29,88,121,String(sp[ids[j]].name));
 }
 if(k==11||k==12){
 for(int j=0;j<6;j++)place(j+2,336+j*107,35,103,122,String(sp[j+2].name));
 place(8,22,113,138,50,"Wave");place(9,171,113,139,50,"Sync");
 }
}
void scopeFrame(Graphics& g,int x,int y,int w,int h){
 Hardware::glass(g,x,y,w,h);
 g.setColour(Colour(0x20b1caee));for(int i=1;i<8;i++)g.drawVerticalLine(x+w*i/8,y+6,y+h-6);
 for(int i=1;i<4;i++)g.drawHorizontalLine(y+h*i/4,x+6,x+w-6);
}
void stereoScope(Graphics& g){
 scopeFrame(g,21,13,282,148);
 auto end=m.head.load();double ll=0,rr=0,lr=0,peak=.025;
 std::array<Point<float>,1024> points{};
 for(int i=0;i<1024;i++){int j=(end-1024+i)%8192;double l=m.ring[2][j].load(),r=m.ring[3][j].load();
 ll+=l*l;rr+=r*r;lr+=l*r;points[i]={float(r-l),float(l+r)};peak=std::max({peak,std::abs(l-r),std::abs(l+r)});}
 Path trace;for(int i=0;i<1024;i++){float x=162+52*points[i].x/peak,y=83-52*points[i].y/peak;if(i)trace.lineTo(x,y);else trace.startNewSubPath(x,y);}
 g.setColour(Colour(0x3385afff));g.strokePath(trace,PathStrokeType(3));g.setColour(Colour(0xff85ddff));g.strokePath(trace,PathStrokeType(.95f));
 g.setFont(Hardware::type(12,.07f,true));g.setColour(Colour(0xffe2edf9));g.drawText("STEREO",32,20,85,18,Justification::centredLeft);
 g.drawText("L",35,70,20,20,Justification::centred);g.drawText("R",269,70,20,20,Justification::centred);
 g.drawText("CORRELATION    "+(ll*rr>1e-16?String(lr/std::sqrt(ll*rr),2):String("--")),31,137,265,19,Justification::centred);
 if(k==4){g.setColour(accent);g.drawText("FLUX",344,12,100,20,Justification::centredLeft);g.drawText("SPACE",788,12,110,20,Justification::centredLeft);g.setColour(Colour(0x36ffffff));g.drawVerticalLine(771,14,157);}
}
void modulation(Graphics& g){
 scopeFrame(g,21,12,290,94);
 for(int c=0;c<2;c++){
 auto y=[&](double t){t=cycle(t+c*v[7]/360);double wave=v[8]?1-4*std::abs(t-.5):std::sin(2*pi*t);return float(59-34*wave*v[3]*.01);};
 Path p;for(int i=0;i<=268;i++){float a=y(i/268.);if(i)p.lineTo(32+i,a);else p.startNewSubPath(32,a);}
 Colour col(c?0xffd598ff:0xff7cdcff);g.setColour(col.withAlpha(.16f));g.strokePath(p,PathStrokeType(5));g.setColour(col);g.strokePath(p,PathStrokeType(1.6f));
 double t=cycle(m.position.load());g.fillEllipse(32+268*t-4,y(t)-4,8,8);
 g.setFont(Hardware::type(12,.06f,true));g.drawText(c?"R":"L",32+c*252,16,16,16,Justification::centred);
 }
}
bool plotGesture=false;
float initialX=0,initialY=0;
bool beginPlot(Point<int> point,bool popup=false){
 if((k==9||k==10)&&Rectangle<int>(21,18,279,217).contains(point)){
 drag=k==9?6:4;second=k==9?-1:3;
 }else if((k==11||k==12)&&Rectangle<int>(21,12,290,94).contains(point)){drag=3;second=7;}
 else return false;
 if(popup){std::vector<RangedAudioParameter*> ps{param(drag)};if(second>=0)ps.push_back(param(second));drag=second=-1;resetMenu(*this,ps);return true;}
 initialY=param(drag)->getValue();param(drag)->beginChangeGesture();
 if(second>=0){initialX=param(second)->getValue();param(second)->beginChangeGesture();}
 plotGesture=true;return true;
}
void adjustPlot(float dx,float dy,bool fineAdjust){
 float speed=fineAdjust?.001f:.005f;
 param(drag)->setValueNotifyingHost(jlimit(0.f,1.f,initialY-dy*speed));
 if(second>=0)param(second)->setValueNotifyingHost(jlimit(0.f,1.f,initialX+dx*speed));
}
void finishGesture(){
 finishTimeTap();
 if(drag>=0)param(drag)->endChangeGesture();
 if(second>=0)param(second)->endChangeGesture();
 drag=second=last=-1;plotGesture=false;
}
~Face()override{stopTimer();finishGesture();}
