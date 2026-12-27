#pragma once
struct Hardware:juce::LookAndFeel_V4{
 using G=juce::Graphics;using C=juce::Colour;
 // Graphics must be released with the final editor, before Windows unloads
 // the VST3. Never retain a native image or graphics device in a DLL static.
 struct Textures{
 const juce::Image grain=[](){juce::Image im(juce::Image::ARGB,128,128,true,juce::SoftwareImageType{});juce::Random rng(982);for(int j=0;j<128;j++)for(int i=0;i<128;i++)im.setPixelAt(i,j,C(rng.nextBool()?0xffffffff:0xff000000).withAlpha(rng.nextFloat()*.012f));juce::Graphics brush(im);for(int k=0;k<540;k++){brush.setColour(C(k%2?0x04ffffff:0x06000000));float x=rng.nextFloat()*128,y=rng.nextFloat()*128;brush.drawLine(x,y,x+42,y,.45f);}return im;}();
 const juce::Image weave=[](){
 juce::Image im(juce::Image::RGB,192,192,true,juce::SoftwareImageType{});
 for(int j=0;j<192;j++)for(int i=0;i<192;i++){
 int a=i/8,b=j/8;bool warp=((a-b+24)%4)<2;
 double u=((warp?i:j)%8+.5)/8.,v=((warp?j:i)%8+.5)/8.;
 double l=.047+(.027+.022*warp)*sin(3.14159*u)*(.6+.4*sin(3.14159*v))+.007*cos(24*u);
 im.setPixelAt(i,j,C::fromFloatRGBA(l,l+.005,l+.009,1));}return im;}();
 const juce::Image cap=[](){juce::Image im(juce::Image::ARGB,256,256,true,juce::SoftwareImageType{});juce::Random rng(912);
 for(int j=0;j<256;j++)for(int i=0;i<256;i++){
 double x=(i-127.5)/128.,y=(j-127.5)/128.,r=hypot(x,y);if(r>1)continue;
 double t=atan2(y,x),light=-(x+y)*.707;
 double l=.61+.15*cos(2*t+1.25)+.12*pow(.5+.5*cos(2*t+1.25),12)+.09*light+.032*sin(268*r)+.045*(rng.nextFloat()-.5);
 if(r>.91)l=.57+.53*light+.12*cos(4*t);
 // Fine concentric machining and a narrow polished bevel under the panel light.
 if(r<.91)l+=.025*cos(92*r)+.055*light;
 if(r>.965)l=.51+.42*light;
 if(r>.989)l=.28+.21*light;
 l=juce::jlimit(.04,.97,l);im.setPixelAt(i,j,C::fromFloatRGBA(l-.012,l,l+.014,1));}
 return im;}();
 };
 juce::SharedResourcePointer<Textures> textures;
 // Shared inset glass, lit from the upper left. Keep the plotting area clear.
 static void glass(G& g,float x,float y,float w,float h,float radius=5){
  juce::Rectangle<float> r(x,y,w,h);
  g.setColour(C(0x36c6d6e5));g.fillRoundedRectangle(r.translated(0,1),radius);
  g.setColour(C(0xff030508));g.fillRoundedRectangle(r.expanded(.8f),radius);
  juce::ColourGradient face(C(0xff17212c),x,y,C(0xff080c12),x+w*.34f,y+h,false);
  face.addColour(.46,C(0xff0c121b));g.setGradientFill(face);g.fillRoundedRectangle(r.reduced(1),radius-1);
  juce::ColourGradient edge(C(0xb0000000),x,y,C(0x00000000),x,y+9,false);
  edge.addColour(.22,C(0x64000000));g.setGradientFill(edge);g.fillRoundedRectangle(r,radius);
  g.setColour(C(0x1faec7da));g.drawRoundedRectangle(r.reduced(.5f),radius,1);
 }
 juce::Label* createSliderTextBox(juce::Slider& s)override{
  auto* label=juce::LookAndFeel_V4::createSliderTextBox(s);
  label->setFont(type(16.f,.008f));
  label->setMinimumHorizontalScale(.78f);
  label->setColour(juce::Label::textColourId,C(0xffedf3fa));
  return label;
 }
 // Inset lettering under the same upper-left light as the panel.
 static void engravedTitle(G& g,const juce::String& title){
  G::ScopedSaveState save(g);
  juce::GlyphArrangement letters;
  letters.addJustifiedText(type(17.5f,.105f,true),title,24,23,360,juce::Justification::left);
  juce::Path cut;
  letters.createPath(cut);
  auto bounds=cut.getBounds();
  cut.applyTransform(juce::AffineTransform::translation(0,17.f-bounds.getCentreY()));
  g.setColour(C(0x728693a1));
  g.fillPath(cut,juce::AffineTransform::translation(.28f,1.06f));
  g.setColour(C(0xff07090b));
  g.strokePath(cut,juce::PathStrokeType(1.14f));
  g.fillPath(cut,juce::AffineTransform::translation(-.24f,-.85f));
  juce::ColourGradient inlay(C(0xff909ba6),0,12,C(0xffdce2e7),0,22,false);
  inlay.addColour(.36,C(0xffc0cbd4));
  g.setGradientFill(inlay);
  g.fillPath(cut);
 }
 static void outputMeter(G& g,float x,float y,float w,float h,float db,bool vertical,bool clipped){
 const float level=juce::jlimit(0.f,1.f,(db+60.f)/60.f);
 using R=juce::Rectangle<float>;
 R track(x,y,w,h);
 auto span=[&](float a,float b){return vertical?R(x,y+h*(1-b),w,h*(b-a)):R(x+w*a,y,w*(b-a),h);};
 g.setColour(C(0xff030609));g.fillRoundedRectangle(track.expanded(1.2f),1.8f);
 g.setColour(C(0xff1c292e));g.fillRect(track);
 juce::ColourGradient light(C(0xff146b52),x,y+h,C(0xffffdc63),vertical?x:x+w,vertical?y:y+h,false);
 light.addColour(.48,C(0xff22ad73));light.addColour(.895,C(0xff72e798));light.addColour(.9,C(0xffeac64a));
 if(level>0){
 auto lit=span(0,level);
 g.setGradientFill(light);g.fillRect(lit);
 juce::ColourGradient glass(C(0x49000000),x,y,C(0x55000000),vertical?x+w:x,vertical?y:y+h,false);
 glass.addColour(.29,C(0x21ffffff));glass.addColour(.56,C(0x00ffffff));
 g.setGradientFill(glass);g.fillRect(lit);
 g.setColour(C(level>.9f?0xffffeba0:0xffa1ffd1));g.fillRect(span(std::max(0.f,level-1.f/(vertical?h:w)),level));
 }
 R lamp=vertical?R(x,y-7,w,3.5f):R(x+w+5,y,4,h);
 g.setColour(C(0xff030608));g.fillRoundedRectangle(lamp.expanded(1),1.5f);
 if(clipped){for(int i=4;i>0;--i){g.setColour(C(0x14ff3028));g.fillRoundedRectangle(lamp.expanded(float(i)),i+1.f);}}
 g.setColour(C(clipped?0xffff433c:0xff352428));g.fillRoundedRectangle(lamp,1);
 if(clipped){g.setColour(C(0x99ffbba9));g.fillRect(lamp.reduced(.7f,.9f));}
 }
 Hardware(){
 setColour(juce::TooltipWindow::backgroundColourId,C(0xff151b22));setColour(juce::TooltipWindow::textColourId,C(0xffedf5ff));setColour(juce::TooltipWindow::outlineColourId,C(0xff73899c));
 for(int id:std::array<int,6>{int(juce::ComboBox::backgroundColourId),int(juce::TextButton::buttonColourId),int(juce::Slider::textBoxBackgroundColourId),int(juce::PopupMenu::backgroundColourId),int(juce::ComboBox::outlineColourId),int(juce::Slider::backgroundColourId)})setColour(id,C(0xff262529));
 setColour(juce::TextButton::buttonOnColourId,C(0xff983f32));setColour(juce::Slider::thumbColourId,C(0xffe6eef5));
 }
 static juce::Font type(float h,float tracking=.085f,bool bold=false){
 #ifdef INFINITY_EMBEDDED_SUITE
 return ::instrumentfonts::font(h,bold?.06f:.012f,bold,!bold&&tracking<.02f);
 #else
 return juce::Font(juce::FontOptions(h,bold?juce::Font::bold:juce::Font::plain)).withExtraKerningFactor(tracking*.78f);
 #endif
 }
 #ifdef INFINITY_EMBEDDED_SUITE
 juce::Typeface::Ptr getTypefaceForFont(const juce::Font& font)override{return ::instrumentfonts::forFont(font);}
 juce::Font getLabelFont(juce::Label& label)override{const auto f=label.getFont();const auto name=f.getTypefaceName();if(name.containsIgnoreCase("Barlow")||name.containsIgnoreCase("Plex"))return f;return ::instrumentfonts::font(f.getHeight(),.012f,f.isBold());}
 juce::Font getComboBoxFont(juce::ComboBox& box)override{return ::instrumentfonts::font(juce::jmin(15.f,box.getHeight()*.65f));}
 juce::Font getPopupMenuFont()override{return ::instrumentfonts::font(14);}
 juce::Font getTextButtonFont(juce::TextButton&,int height)override{return ::instrumentfonts::font(juce::jmin(15.f,height*.55f),.06f,true);}
 #endif
 void drawButtonBackground(G& g,juce::Button& b,const C&,bool over,bool down)override{
 auto r=b.getLocalBounds().toFloat().reduced(1);auto t=b.getButtonText();
 if(b.getProperties().contains("tool")&&!over&&!down)return;
 bool lit=b.getToggleState(),add=t=="+ Add FX";
 C top(add?0xff94d9ff:lit?0xff225270:0xff35393e),bottom(add?0xff65c8ff:lit?0xff18394f:0xff25282c);
 if(lit&&t=="Off"){top=C(0xffb96918);bottom=C(0xff773904);}if(over)top=top.brighter(.14f);
 g.setColour(C(0xff100e10));g.fillRoundedRectangle(r,4);
 r.reduce(1.4f,1.6f);if(down)r.translate(0,1);
 g.setGradientFill(juce::ColourGradient(top,0,0,bottom,0,r.getBottom(),false));g.fillRoundedRectangle(r,3);
 g.setColour(C(0x21ffffff));g.drawRoundedRectangle(r.reduced(.5f),2.5f,.8f); if(lit&&!add&&t!="Off"){g.setColour(C(0x2465c8ff));g.fillRoundedRectangle(r.getCentreX()-9,r.getBottom()-4,18,4,2);g.setColour(C(0xff65c8ff));g.fillRoundedRectangle(r.getCentreX()-7,r.getBottom()-2,14,1.3f,.6f);}
 }
 void drawButtonText(G& g,juce::TextButton& b,bool over,bool)override{
 auto t=b.getButtonText();float x=b.getWidth()*.5f,y=b.getHeight()*.5f;
 g.setColour(C(t=="+ Add FX"?0xff0c1820:over?0xffffffff:0xffe4e7ea).withAlpha(b.isEnabled()?1.f:.32f));
 if(b.getProperties().contains("tool")){
 if(t=="Duplicate"){g.drawRoundedRectangle(x-7,y-7,10,10,1,1.4f);g.fillRoundedRectangle(x-3,y-3,10,10,1);}
 else if(t=="Remove"){g.drawLine(x-5,y-5,x+5,y+5,1.6f);g.drawLine(x-5,y+5,x+5,y-5,1.6f);}
 else{float d=t=="Up"?3:-3;g.drawLine(x-6,y+d,x,y-d,1.6f);g.drawLine(x,y-d,x+6,y+d,1.6f);}return;}
 g.setFont(type(juce::jmin(14.f,b.getHeight()*.53f),.075f,true));g.drawFittedText(t,b.getLocalBounds().reduced(3,0),juce::Justification::centred,1);
 }
 void drawLinearSlider(G& g,int x,int y,int w,int h,float pos,float low,float high,juce::Slider::SliderStyle style,juce::Slider& s)override{
 if(style==juce::Slider::LinearVertical&&s.getProperties().contains("eq")){
 float cx=x+w*.5f,zero=y+h*.5f;auto tint=s.findColour(juce::Slider::trackColourId);
 g.setColour(C(0xff080a0e));g.fillRoundedRectangle(cx-3,y,6,h,3);
 g.setColour(C(0x45ffffff));for(int i=0;i<=6;i++)g.drawLine(cx-9,y+i*h/6.f,cx-5,y+i*h/6.f,1);
 g.setColour(tint);g.fillRect(cx-1.5f,std::min(pos,zero),3.f,std::abs(pos-zero));g.fillRoundedRectangle(cx-9,pos-5,18,10,3);
 g.setColour(C(0xff0e141c));g.drawLine(cx-6,pos,cx+6,pos,1.5f);return;}
 if(style==juce::Slider::LinearVertical&&s.getProperties().contains("rail")){
 float cx=x+w*.5f;g.setColour(C(0xff080b0e));g.fillRoundedRectangle(cx-3,y,6,h,2);
 g.setColour(C(0xff8cd8ff));g.fillRect(cx-1,pos,2.f,juce::jmax(0.f,y+h-pos));
 g.setColour(C(0xff050608));g.fillRoundedRectangle(cx-13,pos-7,26,16,3);
 g.setGradientFill(juce::ColourGradient(C(0xfff5faff),cx,pos-6,C(0xff607180),cx,pos+6,false));g.fillRoundedRectangle(cx-12,pos-6,24,12,2);
 g.setColour(C(0xff142331));g.drawLine(cx-11,pos,cx+11,pos,1.6f);return;}
 if(style==juce::Slider::LinearBar && s.getProperties().contains("split")){
 g.setColour(C(0x25ffffff));g.fillRect(x,y+h-2,w,1);g.setColour(C(0xff85cbef));g.fillRect(float(x),float(y+h-2),juce::jlimit(0.f,float(w),pos-x),1.f);return;}
 if(style!=juce::Slider::LinearHorizontal)return LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,low,high,style,s);
 float cy=y+h*.5f;g.setColour(C(0xff100f10));g.fillRoundedRectangle(float(x),cy-2,float(w),4,2);
 g.setColour(C(0xff85cbef));g.drawLine(x,cy,pos,cy,1.4f);
 g.setColour(C(0xaa000000));g.fillRoundedRectangle(pos-5,cy-8,12,20,2);
 g.setGradientFill(juce::ColourGradient(C(0xffefebe2),pos-5,cy-9,C(0xff736f6b),pos+5,cy+9,false));g.fillRoundedRectangle(pos-5,cy-9,10,18,2);
 g.setColour(C(0xff382c29));g.drawLine(pos-4,cy,pos+4,cy,1.6f);
 }
 void drawComboBox(G& g,int w,int h,bool,int,int,int,int,juce::ComboBox&)override{
 g.setColour(C(0xff16181b));g.fillRoundedRectangle(.5f,.5f,w-1.f,h-1.f,4);g.setColour(C(0xff48474a));g.drawRoundedRectangle(.5f,.5f,w-1.f,h-1.f,4,1);
 g.setColour(C(0xffcfbfa7));g.drawLine(w-15,h*.44f,w-11,h*.59f,1.4f);g.drawLine(w-11,h*.59f,w-7,h*.44f,1.4f);}
 static void meter(G& g,float x,float y,float w,float h,float fraction,C colour){
 g.setColour(C(0xff252c35));g.fillRoundedRectangle(x,y,w,h,h*.45f);
 float n=w*juce::jlimit(0.f,1.f,fraction);if(n<.1f)return;
 g.setGradientFill(juce::ColourGradient(colour.darker(.42f),x,y,colour.brighter(.18f),x+n,y,false));g.fillRoundedRectangle(x,y,n,h,std::min(n,h)*.42f);
 g.setColour(C(0x55ffffff));g.fillRoundedRectangle(x+1,y+1,std::max(0.f,n-2),.8f,.4f);
 }
 static void panel(G& g,int x,int y,int w,int h,unsigned top,unsigned bottom){
 g.setGradientFill(juce::ColourGradient(C(top),x,y,C(bottom),x+.10f*w,y+h,false));g.fillRect(x,y,w,h);
 const juce::SharedResourcePointer<Textures> keep;const auto& grain=keep->grain;
 g.setTiledImageFill(grain,0,0,1);g.fillRect(x,y,w,h);
 g.setColour(C(0x25ffffff));g.drawHorizontalLine(y,float(x),float(x+w));g.setColour(C(0xaa100c0b));g.drawRect(x,y,w,h);
 }
 static void carbon(G& g,int x,int width,int height){
 const juce::SharedResourcePointer<Textures> keep;const auto& weave=keep->weave;
 G::ScopedSaveState save(g);g.reduceClipRegion(x,0,width,height);
 g.setTiledImageFill(weave,x,0,1);g.fillRect(x,0,width,height);
 juce::ColourGradient sheen(C(0xee020507),x,0,C(0xff040607),x+width,0,false);
 sheen.addColour(.12,C(0x224c5258));sheen.addColour(.17,C(0x237f858b));sheen.addColour(.24,C(0x131d2830));sheen.addColour(.75,C(0x2200060b));
 g.setGradientFill(sheen);g.fillRect(x,0,width,height);
 g.setColour(C(0x66aebfca));g.drawVerticalLine(x+2,0,height);
 for(int y:{21,height-21}){float cx=x+width*.5f;g.setColour(C(0xff05070a));g.fillEllipse(cx-6,y-6,12,12);g.setColour(C(0xff56626c));g.drawEllipse(cx-5,y-5,10,10,.8f);g.drawLine(cx-2,y+2,cx+2,y-2,1.2f);}
 }
 void drawRotarySlider(G& g,int x,int y,int w,int h,float value,float start,float end,juce::Slider& knob)override{
 float cx=x+w*.5f,cy=y+h*.5f,r=std::min(w,h)*.353f;
 if(r<4)return;
 float a=start+value*(end-start);auto disc=[&](float z,C hi,C lo){g.setGradientFill(juce::ColourGradient(hi,cx-z*.5f,cy-z,lo,cx+z*.5f,cy+z,false));g.fillEllipse(cx-z,cy-z,z*2,z*2);};
 for(int i=0;i<=10;i++){float a=start+(end-start)*i/10.f,u=sin(a),v=-cos(a),a1=r+3,a2=juce::jmin(r+(i%2?6.f:9.f),std::min(w,h)*.49f);g.setColour(C(i%2?0xff78848f:0xffc3cbd2));g.drawLine(cx+a1*u,cy+a1*v,cx+a2*u,cy+a2*v,i%2?1:1.6f);}

 float blur=r*.43f;
 juce::ColourGradient shadow(C(0xdb000000),cx+2,cy+3,C(0x00000000),cx+2+r+blur,cy+3,true);
 shadow.addColour(.62,C(0x98000000));shadow.addColour(.82,C(0x41000000));
 g.setGradientFill(shadow);g.fillEllipse(cx+2-r-blur,cy+3-r-blur,2*(r+blur),2*(r+blur));
 juce::Path track;track.addCentredArc(cx,cy,r+2,r+2,0,start,end,true);
 g.setColour(C(0xff0a0e12));g.strokePath(track,juce::PathStrokeType(2.8f));
 auto range=knob.getRange();
 float origin=range.getStart()<0&&range.getEnd()>0
   ?start+float(knob.valueToProportionOfLength(0))*(end-start):start;
 juce::Path scale;scale.addCentredArc(cx,cy,r+2,r+2,0,std::min(origin,a),std::max(origin,a),true);
 const bool cutoffMacro=bool(knob.getProperties()["mainCutoffMacro"]);auto accent=knob.findColour(0x2345678,true);if(cutoffMacro)accent=C(0xffba81f2);else if(!accent.isOpaque())accent=C(0xff65c8ff);bool hover=knob.isMouseOverOrDragging();g.setColour(accent.withAlpha(hover?.24f:.095f));g.strokePath(scale,juce::PathStrokeType(hover?5.f:3.5f));g.setColour(hover?accent.brighter(.22f):accent);g.strokePath(scale,juce::PathStrokeType(1.25f));
 disc(r,C(0xff050505),C(0xff050505));disc(r-1,C(0xff44484d),C(0xff090809));
 for(int i=0;i<32;i++){float a=i*.19634954f;g.setColour(C(0x99050404));g.drawLine(cx+.82f*r*sin(a),cy+.82f*r*cos(a),cx+r*sin(a),cy+r*cos(a),r*.055f);}
 disc(.79f*r,C(0xff343232),C(0xff080708));disc(.64f*r,C(0xff020202),C(0xff676567));disc(.59f*r,C(0xffede7dd),C(0xff484345));

 g.setImageResamplingQuality(G::highResamplingQuality);
 g.drawImage(textures->cap,juce::Rectangle<float>(cx-.60f*r,cy-.60f*r,1.2f*r,1.2f*r));
 if(cutoffMacro){g.setColour(C(0x887b36b5));g.fillEllipse(cx-.59f*r,cy-.59f*r,1.18f*r,1.18f*r);g.setColour(accent);g.drawEllipse(cx-.61f*r,cy-.61f*r,1.22f*r,1.22f*r,1.35f);}
 float u=sin(a),v=-cos(a);
 g.setColour(C(0xff06090c));g.drawLine(cx+.62f*r*u,cy+.62f*r*v,cx+1.03f*r*u,cy+1.03f*r*v,3.5f);
 g.setColour(accent.interpolatedWith(juce::Colours::white,.72f));g.drawLine(cx+.65f*r*u,cy+.65f*r*v,cx+1.01f*r*u,cy+1.01f*r*v,2.1f);
 }
};
