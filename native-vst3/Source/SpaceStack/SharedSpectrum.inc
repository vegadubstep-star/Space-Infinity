// UI-only analyser. Pack both channels into one transform to retain anti-phase energy.
static constexpr int N=8192;
std::array<impulse::Z,N> bins{};
std::array<float,N/2> amplitude{};
unsigned lastHead=~0u;int lastMode=-1;
template<class Buffer> void analyseBuffer(Buffer& m,int source,int bank){
 unsigned h=m.head.load();int mode=source*4+bank;
 if(h==lastHead&&mode==lastMode)return;
 bool reset=lastMode!=mode;lastHead=h;lastMode=mode;
 static const auto window=[](){std::array<float,N> w{};for(int i=0;i<N;i++)w[i]=float((1-std::cos(MathConstants<double>::twoPi*i/N))*2/N);return w;}();
 for(int i=0;i<N;i++){unsigned j=(h+i)%N;bins[i]=impulse::Z(m.ring[source][j].load(),m.ring[source+1][j].load())*window[i];}
 impulse::fft(bins,false);
 for(int i=1;i<N/2;i++){
 auto a=bins[i],b=std::conj(bins[N-i]),l=(a+b)*.5f,r=(a-b)*impulse::Z(0,-.5f);
 float f=bank==1?std::abs(l+r)*.5f:bank==2?std::abs(l-r)*.5f:std::sqrt((std::norm(l)+std::norm(r))*.5f);
 amplitude[i]=reset?f:std::max(f,amplitude[i]*.935f);
 }
}
void drawSpectrum(Graphics& g,double sr){
 // Interpolate between bins at low frequencies and preserve narrow peaks at high frequencies.
 int w=graph.getWidth(),x0=graph.getX();float base=graph.getBottom();
 std::vector<float> level(w+1);
 for(int x=0;x<=w;x++){
 double b=hz(x0+x)*N/sr;if(b>=N/2-1)continue;
 int i=int(b);float a=amplitude[i]+float(b-i)*(amplitude[i+1]-amplitude[i]);
 double half=b*3.454/w;
 for(int j=std::max(1,int(std::ceil(b-half)));j<=std::min(N/2-1,int(b+half));j++)a=std::max(a,amplitude[j]);
 level[x]=std::clamp(float((84+20*std::log10(a+1e-9))/84),0.f,1.f);
 }
 if(overlay.getSelectedId()>=3){
 // Full-height frequency energy. Dark blue at silence, violet through rose to amber at peaks.
 ColourGradient palette(Colour(0xff101522),0,0,Colour(0xffffcd73),1,0,false);
 palette.addColour(.22,Colour(0xff24213f));palette.addColour(.48,Colour(0xff532453));palette.addColour(.70,Colour(0xff9a314c));palette.addColour(.86,Colour(0xffd65d46));
 for(int x=0;x<w;x++){float energy=0;for(int j=-3;j<=3;j++)energy+=level[std::clamp(x+j,0,w)]*(4-std::abs(j))/16.f;
 g.setColour(palette.getColourAtPosition(energy));g.drawVerticalLine(x0+x,graph.getY(),base);}
 ColourGradient shade(Colour(0x77081120),0,graph.getY(),Colour(0xb008101c),0,base,false);shade.addColour(.48,Colours::transparentBlack);
 g.setGradientFill(shade);g.fillRect(graph);
 if(overlay.getSelectedId()==3)return;
 }
 Path trace;
 for(int x=0;x<=w;x++){
 double power=0,weight=0;
 for(int d=-10;d<=10;d++){static const auto weights=[](){std::array<double,11> a{};for(int i=0;i<=10;i++)a[i]=std::exp(-i*i/25.);return a;}();double q=weights[std::abs(d)];float z=level[std::clamp(x+d,0,w)];power+=q*z*z*z*z;weight+=q;}
 float y=base-(graph.getHeight()-6)*float(std::sqrt(std::sqrt(power/weight)));
 if(x==0){trace.startNewSubPath(x0,y);}else trace.lineTo(x0+x,y);
 }
 Path fill(trace);fill.lineTo(x0+w,base);fill.lineTo(x0,base);fill.closeSubPath();
 ColourGradient fog(Colour(0xad65cfff),0,graph.getY(),Colour(0x0c3072bd),0,base,false);
 fog.addColour(.58,Colour(0x685192d9));g.setGradientFill(fog);g.fillPath(fill);
 g.setColour(Colour(0x226acaff));g.strokePath(trace,PathStrokeType(4));
 g.setColour(Colour(0xb78edfff));g.strokePath(trace,PathStrokeType(1.1f));

}
