ResetChoice overlay;
std::unique_ptr<Bound<Tree::ComboBoxAttachment>> displayLink,sourceLink;
TextButton pick[7];ResetButton mute{"Bypass band"},soloBand{"Solo"};
int active=3;
int currentBand()const{return 2+49*bank+7*active;}
void choose(int j){active=j;eqLayout();}
TextButton cuts[2];
bool isCut(int n){return v[n+3]==3||v[n+3]==4;}
double cutStart=0,cutHz=0;
float nodeY(int n){
 if(!isCut(n))return gy(v[n+1]);
 EqCascade c;double sr=m.sr.load();c.tune(v,(n-2)/7,sr);
 return gy(clip(20*std::log10(c.mag(v[n],sr)+1e-12),-18,18));
}
void syncEq(){
 for(int j=0;j<2;j++){int n=2+49*bank+42*j;
 cuts[j].setToggleState(v[n+3]==4-j&&!v[n+5],dontSendNotification);}

 mute.parameter=param(currentBand()+5);soloBand.parameter=param(currentBand()+6);
 int n=currentBand();mute.setToggleState(param(n+5)->getValue()>.5f,dontSendNotification);
 soloBand.setToggleState(param(n+6)->getValue()>.5f,dontSendNotification);
}
void setupEq(){
 graph={42,54,683,273};
 for(int j=0;j<2;j++){
 auto& b=cuts[j];addAndMakeVisible(b);b.setName(j?"EQ high cut":"EQ bass cut");b.setButtonText(j?"High Cut":"Bass Cut");b.setBounds(300+j*83,12,80,29);
 b.setTooltip("Steep, flat 96 dB/oct cut using the outer band. Drag its node sideways for cutoff, vertically for slope; scroll for resonance.");
 b.onClick=[this,j]{values();choose(j*6);int n=currentBand();
 if(v[n+3]==4-j)one(n+5,!v[n+5]);else {one(n,j?16000:80);steepCut(n,j==0);}
 values();syncEq();repaint();};
 }
 addAndMakeVisible(analyser);analyser.addItemList(StringArray{"Pre EQ","Post EQ"},1);analyser.setBounds(615,12,110,29);
 addAndMakeVisible(overlay);overlay.addItemList(StringArray{"Off","Spectrum","Heatmap","Heatmap + spectrum"},1);overlay.setBounds(469,12,141,29);
 displayLink=std::make_unique<Bound<Tree::ComboBoxAttachment>>(m.st.tree,m.st.pre+"eqView",overlay);
 sourceLink=std::make_unique<Bound<Tree::ComboBoxAttachment>>(m.st.tree,m.st.pre+"eqSource",analyser);
 for(int j=0;j<3;j++){addAndMakeVisible(tabs[j]);tabs[j].setButtonText(StringArray{"Stereo","Mid","Side"}[j]);tabs[j].setBounds(21+91*j,12,87,29);tabs[j].onClick=[this,j]{bank=j;eqLayout();};}
 for(int j=0;j<7;j++){addAndMakeVisible(pick[j]);pick[j].setButtonText(String(j+1));pick[j].setBounds(737+j*35,54,33,26);pick[j].onClick=[this,j]{choose(j);};}
 addAndMakeVisible(mute);addAndMakeVisible(soloBand);mute.setBounds(756,360,138,31);soloBand.setBounds(902,360,76,31);
 mute.onClick=[this]{int i=currentBand()+5;one(i,1-param(i)->getValue());syncEq();};
 soloBand.onClick=[this]{int i=currentBand()+6;bool enable=param(i)->getValue()<.5f;for(int j=8;j<149;j+=7)if(j!=i&&param(j)->getValue()>.5f)one(j,0);one(i,enable);syncEq();};
 eqLayout();
}
void eqLayout(){
 for(int i=2;i<int(sp.size());i++){auto& c=*controls[i];c.label.setVisible(false);c.menu.setVisible(false);c.knob.setVisible(false);}
 for(int j=0;j<3;j++)tabs[j].setToggleState(j==bank,dontSendNotification);
 for(int j=0;j<7;j++){
 pick[j].setToggleState(active==j,dontSendNotification);
 auto& s=controls[3+49*bank+7*j]->knob;bool visible=s.isVisible();s.setVisible(true);if(visible)continue;s.setBounds(736+j*35,84,35,243);
 s.setSliderStyle(Slider::LinearVertical);s.setTextBoxStyle(Slider::TextBoxBelow,false,35,21);
 s.setColour(Slider::trackColourId,colour(j));s.getProperties().set("eq",true);
 s.setDoubleClickReturnValue(true,0);s.onDragStart=[this,j]{if(active!=j)choose(j);};
 s.textFromValueFunction=[](double x){return String(x,1);};s.updateText();
 }
 int n=currentBand();
 place(n+3,114,340,147,58,"TYPE");place(n+4,273,340,83,58,"dB / OCT");
 for(int j:{0,2}){int i=n+j;place(i,j?553:373,340,168,58,j?"Q / WIDTH":"FREQUENCY");
 auto& s=controls[i]->knob;s.setSliderStyle(Slider::LinearHorizontal);s.setTextBoxStyle(Slider::TextBoxRight,false,70,23);
 if(!j)s.setTextValueSuffix(" Hz");s.setDoubleClickReturnValue(true,sp[i].d);}
 for(int j:{0,2,3,4})controls[n+j]->label.setFont(Hardware::type(12,.08f,true));
 syncEq();repaint();
}
void eqFrame(Graphics& g){
 g.setFont(Hardware::type(12,.08f,true));g.setColour(Colour(0xffb9cad9));
 g.drawText("BAND GAIN   /   dB",735,12,249,29,Justification::centred);
 for(int d=-12;d<=12;d+=6)g.drawText(String(d),2,int(gy(d))-9,34,18,Justification::centredRight);
 g.setColour(colour(active));g.setFont(Hardware::type(16,.08f,true));g.drawText("BAND "+String(active+1),16,351,91,37,Justification::centred);
}
