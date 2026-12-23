#include "../Source/PluginEditor.h"
#include "../Source/ExtendedPanel.h"
#include "../Source/StudioRack.h"
#include "../Source/SpaceStackFx.h"
#include "../Source/LogoArtwork.h"
#include <iostream>
#include <stdexcept>
namespace {
void need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void set(SpaceInfinityProcessor& p,const juce::String& id,float value){auto* a=p.state.getParameter(id);need(a!=nullptr,"parameter missing");a->setValueNotifyingHost(a->convertTo0to1(value));}
float get(SpaceInfinityProcessor& p,const char* id){return p.state.getRawParameterValue(id)->load();}
void clean(SpaceInfinityProcessor& p){p.loadPreset(0);for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","osc2Enabled"})set(p,id,0);set(p,"subLevel",0);set(p,"noiseLevel",0);set(p,"drive",0);set(p,"analogueCharacter",0);set(p,"routeA",1);set(p,"ampTimed",1);set(p,"attack",0);set(p,"ampSustain",1);set(p,"gain",.3f);set(p,"osc1PhaseReset",1);set(p,"osc2PhaseReset",1);set(p,"filterEnvAmount",0);set(p,"filterVelocity",0);set(p,"lfodepth",0);}
std::vector<float> capture(float amount,bool lab,int range=0){auto p=std::make_unique<SpaceInfinityProcessor>();clean(*p);set(*p,"wave",0);set(*p,"analogueLabRange",float(range));set(*p,"analogueLabEnabled",lab?1:0);set(*p,"analogueVCADrive",amount);set(*p,"analogueAsymmetry",amount);p->prepareToPlay(48000,128);juce::AudioBuffer<float> b(2,128);std::vector<float> out;for(int n=0;n<100;++n){juce::MidiBuffer midi;if(n==0)midi.addEvent(juce::MidiMessage::noteOn(1,48,.9f),0);p->processBlock(b,midi);for(int i=0;i<128;++i)out.push_back(b.getSample(0,i));}return out;}
juce::Component* find(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* f=find(*child,name))return f;return nullptr;}
juce::MouseEvent event(juce::Component& c,juce::Point<float> point,juce::Point<float> start,bool dragged){return {juce::Desktop::getInstance().getMainMouseSource(),point,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,&c,&c,juce::Time::getCurrentTime(),start,juce::Time::getCurrentTime(),1,dragged};}
}
std::array<double,2> sawAlias(bool updated,int rateFactor,int captureStart=32,bool upstream=true){auto p=std::make_unique<SpaceInfinityProcessor>();p->useRateArchitectureForTesting(rateFactor);p->useNativeEdgeQualityForTesting(rateFactor==1);p->useCircuitOnsetForTesting(upstream);clean(*p);/* coherent single oscillator: exclude intentional signature drift and ensemble spread from alias-bin measurement */for(auto id:{"signatureVoicing","soundLife","osc1Rand","ensembleUnison","osc1Width","analogueLabEnabled","osc1Tune","osc1Detune","pitchEnvAmount","pitchBend"})set(*p,id,0);set(*p,"engineMode",1);set(*p,"manualUnison",1);set(*p,"osc1Unison",1);set(*p,"cleanVCO",updated?1:0);set(*p,"routeA",0);set(*p,"wave",0);set(*p,"mix",0);set(*p,"concertPitch",439.453125f);p->prepareToPlay(48000,128);constexpr int size=4096;std::vector<float> spectrum(size*2,0);juce::AudioBuffer<float> b(2,128);for(int block=0;block<captureStart+32;++block){juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,93,1.0f),0);p->processBlock(b,midi);if(block>=captureStart)for(int i=0;i<128;++i)spectrum[size_t((block-captureStart)*128+i)]=b.getSample(0,i);}// 150 cycles/4096 samples implies a 2048-sample exact discrete period.
    // A time-invariant fundamental/alias waveform repeats exactly; any
    // nonperiodic residual is transient, modulation, or numerical variance,
    // not a stationary alias. Log this floor without subtracting it from
    // either mandatory FFT gate.
    if(rateFactor==1){
        double energy=0,difference=0,meanDelta=0,earlyMean=0,lateMean=0;
        for(int i=0;i<size/2;++i){
            const double a=spectrum[size_t(i)],b=spectrum[size_t(i+size/2)];
            energy+=.5*(a*a+b*b);difference+=(a-b)*(a-b);
            meanDelta+=a-b;earlyMean+=a;lateMean+=b;
        }
        const double n=size/2;
        std::cout<<"VCO period diagnostic clean "<<updated<<" start "<<captureStart
                 <<" relative period difference "<<difference/(energy+1.e-30)
                 <<" mean difference "<<meanDelta/n<<" first/second mean "<<earlyMean/n<<" / "<<lateMean/n<<'\n';
    }
    juce::dsp::FFT fft(12);fft.performFrequencyOnlyForwardTransform(spectrum.data());double alias=0,total=0;for(int bin=1;bin<size/2;++bin){const double e=spectrum[size_t(bin)]*spectrum[size_t(bin)];total+=e;const int distance=std::min(bin%150,150-bin%150);if(distance>1)alias+=e;}return {alias/total,spectrum[150]};}
namespace {
struct OnsetCapture {
    std::vector<float> audio;
    double peak=0,step=0,settled1=0,settled2=0,tail=0;
};
OnsetCapture captureCircuitOnsets(bool upstream,int rateFactor,bool hq,int voiceMode,bool sub,bool steal,const juce::File* sample=nullptr){
    auto p=std::make_unique<SpaceInfinityProcessor>();
    p->useRateArchitectureForTesting(rateFactor);
    p->useNativeEdgeQualityForTesting(hq);
    p->useCircuitOnsetForTesting(upstream);
    clean(*p);
    set(*p,"voiceMode",float(voiceMode));set(*p,"glideTime",.055f);
    set(*p,"declickEnabled",1);set(*p,"gain",.12f);set(*p,"release",.18f);
    set(*p,"source",0);set(*p,"routeA",0);set(*p,"routeSub",0);
    set(*p,"manualUnison",1);set(*p,"osc1Unison",1);set(*p,"osc1Rand",0);
    set(*p,"osc1Width",.25f);set(*p,"osc1Pan",.1f);
    set(*p,"cleanVCO",1);set(*p,"wave",0);
    set(*p,"engineMode",0);set(*p,"signatureVoicing",.45f);set(*p,"soundLife",0);
    set(*p,"analogueLabEnabled",0);
    set(*p,"subEnabled",sub?1.f:0.f);set(*p,"subLevel",sub?.35f:0.f);
    if(sample){need(p->importSample(*sample).wasOk(),"onset sample fixture import");set(*p,"source",3);set(*p,"sampleRoot",69);set(*p,"sampleLoop",1);}
    p->prepareToPlay(48000,128);
    OnsetCapture result;
    result.audio.reserve(520*256);
    juce::AudioBuffer<float> b(2,128);
    float previous[2]{};
    for(int block=0;block<520;++block){
        juce::MidiBuffer midi;
        if(block==0){
            if(steal){for(int note=48;note<72;++note)midi.addEvent(juce::MidiMessage::noteOn(1,note,.35f),17);}
            else midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),17);
        }
        // 25th note steals an active slot; mono re-triggers, legato follows
        // held-note selection without resetting its existing circuit.
        if(block==192)midi.addEvent(juce::MidiMessage::noteOn(1,72,.8f),17);
        if(block==384){for(int note=48;note<=72;++note)midi.addEvent(juce::MidiMessage::noteOff(1,note),17);}
        p->processBlock(b,midi);
        for(int n=0;n<128;++n)for(int ch=0;ch<2;++ch){
            const float x=b.getSample(ch,n);
            need(std::isfinite(x),"finite onset/retrigger/release");
            result.audio.push_back(x);
            result.peak=(std::max)(result.peak,std::abs(double(x)));
            result.step=(std::max)(result.step,std::abs(double(x)-previous[ch]));
            previous[ch]=x;
            const double energy=double(x)*x;
            if(block>=160&&block<184)result.settled1+=energy;
            if(block>=352&&block<376)result.settled2+=energy;
            if(block>=385&&block<445)result.tail+=energy;
        }
    }
    return result;
}
void testCircuitOnsets(){
    for(int mode:{0,1,2})for(bool withSub:{false,true}){
        const bool steal=mode==0&&withSub;
        const auto a=captureCircuitOnsets(false,1,true,mode,withSub,steal);
        const auto b=captureCircuitOnsets(true,1,true,mode,withSub,steal);
        std::cout<<"HQ onset mode "<<mode<<" sub "<<withSub<<" steal "<<steal
                 <<" peak "<<a.peak<<" -> "<<b.peak<<" max step "<<a.step<<" -> "<<b.step
                 <<" settled1 "<<a.settled1<<" -> "<<b.settled1
                 <<" settled2 "<<a.settled2<<" -> "<<b.settled2
                 <<" tail "<<a.tail<<" -> "<<b.tail<<'\n';
        need(a.settled1>1.e-6&&a.settled2>1.e-6&&a.tail>1.e-8,"onset fixture audible, including release");
        need(b.audio!=a.audio,"native onset placement actually exercised");
        for(auto energy:{std::array<double,2>{a.settled1,b.settled1},std::array<double,2>{a.settled2,b.settled2},std::array<double,2>{a.tail,b.tail}})
            need(energy[1]>=energy[0]*.95&&energy[1]<=energy[0]*1.05,"no settled or release energy cut from onset placement");
        // Compare the actual maximum step and peak with the unchanged
        // renderer on the same events (not an absolute click/no-click claim).
        need(b.step<=(std::max)(.002,a.step*1.2),"no large new onset/retrigger discontinuity");
        need(b.peak<=(std::max)(.002,a.peak*1.1),"no new onset overload");
    }
    for(int factor:{1,4}){
        const bool hq=factor==4; // 1x basic or 4x even with HQ flag.
        const auto a=captureCircuitOnsets(false,factor,hq,1,true,false);
        const auto b=captureCircuitOnsets(true,factor,hq,1,true,false);
        need(a.audio==b.audio,"4x and basic 1x unchanged by native onset option");
    }
}
}
int runAnalogueTailProbe(){for(int variant=0;variant<5;++variant){auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(1);if(variant==1||variant==4)set(*p,"analogueLabEnabled",0);if(variant==2||variant==4)set(*p,"stereoFilterUpgrade",0);if(variant==3||variant==4)set(*p,"cleanVCO",0);p->prepareToPlay(48000,256);juce::AudioBuffer<float> b(2,256);double early=0,late=0,last=0;for(int block=0;block<5569;++block){juce::MidiBuffer midi;for(int note:{48,55,60}){if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,note,.75f),0);if(block==4125)midi.addEvent(juce::MidiMessage::noteOff(1,note),0);}p->processBlock(b,midi);for(int ch=0;ch<2;++ch)for(int sample=0;sample<256;++sample){const double e=b.getSample(ch,sample)*b.getSample(ch,sample);if(block>=4126&&block<4406)early+=e;if(block>=5006&&block<5194)late+=e;if(block>=5381)last+=e;}}std::cout<<"Tail probe "<<variant<<" early "<<early<<" late "<<late<<" final "<<last<<std::endl;}return 0;}
int runAnalogueExpansionSmoke(){try{
    {juce::Image master(juce::Image::ARGB,1000,700,true,juce::SoftwareImageType{});{juce::Graphics g(master);g.fillAll(juce::Colours::black);g.setColour(juce::Colours::white);g.fillRect(300,300,600,20);g.fillRect(300,300,70,160);g.fillRect(300,370,450,20);}LogoArtwork artwork(master);for(const auto& image:{artwork.metal,artwork.light,artwork.shadow}){need(image.isValid()&&image.getWidth()==1000&&image.getHeight()==232,"complete high-DPI logo tile");need(image.getPixelData()->createType()->getTypeID()==juce::SoftwareImageType{}.getTypeID(),"logo has independent software backing");for(float scale:{1.0f,1.25f,1.5f,2.0f,3.0f,4.0f}){const int width=juce::roundToInt(250*scale),height=juce::roundToInt(58*scale);juce::Image target(juce::Image::ARGB,width,height,true,juce::SoftwareImageType{});{juce::Graphics g(target);g.drawImageWithin(image,0,0,width,height,juce::RectanglePlacement::centred,false);}juce::Rectangle<int> visible;for(int y=0;y<height;++y)for(int x=0;x<width;++x)if(target.getPixelAt(x,y).getAlpha()>80)visible=visible.getUnion({x,y,1,1});need(visible.getHeight()>height*.85f&&visible.getBottom()>height*.9f,"lower logo strokes retained at every DPI scale");}}}

    for(double rate:{44100.0,48000.0,96000.0})for(float curve:{-1.0f,0.0f,1.0f}){AnalogueEnvelope env;for(int i=0;i<int(rate*.025);++i)env.next(false,rate,.01f,.02f,.3f,.02f,.03f,curve,curve,curve);need(std::abs(env.level-1)<.00001,"hold stays at full level after attack");for(int i=0;i<int(rate*.045);++i)env.next(false,rate,.01f,.02f,.3f,.02f,.03f,curve,curve,curve);need(std::abs(env.level-.3f)<.00001,"hold enters decay then exact sustain");for(int i=0;i<int(rate*.021)+3;++i)env.next(true,rate,.01f,.02f,.3f,.02f,.03f,curve,curve,curve);need(env.level==0,"contoured release reaches zero");}
    for(float shape:{-1.0f,0.0f,1.0f}){need(AnalogueEnvelope::charge(0,shape)==0&&AnalogueEnvelope::charge(1,shape)==1,"contour exact endpoints");float previous=0;for(int i=0;i<=100;++i){const float next=AnalogueEnvelope::charge(i/100.0,shape);need(next>=previous&&next>=0&&next<=1,"monotonic bounded capacitor contour");previous=next;}}need(std::abs(AnalogueEnvelope::charge(.5,-.5f)-.5)<.000001,"linear contour available");
    for(double rate:{44100.0,48000.0,96000.0}){AnalogueColour neutral,colour,silent;const auto zero=AnalogueColourSettings::make(0,0,0,0,rate),full=AnalogueColourSettings::make(1,1,1,1,rate);for(int i=0;i<int(rate*2);++i){const float in=i<int(rate)?2*std::sin(float(i)*.17f):0;need(neutral.process(in,zero,0)==in,"zero analogue colour is exact bypass");const float out=colour.process(in,full,0);need(std::isfinite(out)&&std::abs(out)<8,"maximum colour stable");need(silent.process(0,full,0)==0,"colour does not generate hiss or signal from silence");if(i>int(rate*1.9))need(std::abs(out)<.00001,"colour memory decays after silence");}}
    {AnalogueColour edge;const auto tiny=AnalogueColourSettings::voltage(.0000001f,0,0,0,48000,1);need(std::abs(edge.process(.25f,tiny,0)-.25f)<.001f,"voltage drive approaches bypass continuously at zero");}
    auto a=capture(0,true),b=capture(1,true),off=capture(1,false);need(a==off,"component master bypass restores exact neutral audio");double change=0;for(size_t i=0;i<a.size();++i)change+=std::abs(a[i]-b[i]);need(change>.1,"VCA colour changes actual output");
    auto voltage=capture(1,true,1),voltageOff=capture(1,false,1);need(a==voltageOff,"new lab range retains exact master bypass");double ea=0,eb=0,cross=0,ma=0,mb=0;for(size_t i=2048;i<b.size();++i){ma+=b[i];mb+=voltage[i];}const double count=double(b.size()-2048);ma/=count;mb/=count;for(size_t i=2048;i<b.size();++i){const double x=b[i]-ma,y=voltage[i]-mb;ea+=x*x;eb+=y*y;cross+=x*y;}const double correlation=cross/std::sqrt(ea*eb);std::cout<<"Analogue Lab calibrated/Studio matched-level waveform correlation "<<correlation<<std::endl;need(correlation<.995,"Studio voltage drive changes tone beyond a volume adjustment");
    for(int mode=0;mode<7;++mode)for(int source=0;source<4;++source){auto p=std::make_unique<SpaceInfinityProcessor>();clean(*p);set(*p,"filterMode",float(mode));set(*p,"cutoff",1400);set(*p,"res",.5f);set(*p,"analogueCharacter",.4f);set(*p,"stereoFilterUpgrade",1);if(source==0)set(*p,"osc1Pan",1);if(source==1){set(*p,"osc1Enabled",0);set(*p,"osc2Enabled",1);set(*p,"mix",1);set(*p,"osc2Pan",1);}if(source==2){set(*p,"osc1Enabled",0);set(*p,"subLevel",.7f);set(*p,"subPan",1);set(*p,"routeSub",1);}if(source==3){set(*p,"osc1Enabled",0);set(*p,"noiseLevel",.5f);set(*p,"noisePan",1);set(*p,"routeNoise",1);}p->prepareToPlay(48000,128);juce::AudioBuffer<float> audio(2,128);double left=0,right=0;for(int n=0;n<100;++n){juce::MidiBuffer midi;if(n==0)midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),0);p->processBlock(audio,midi);if(n>20)for(int i=0;i<128;++i){const float l=audio.getSample(0,i),r=audio.getSample(1,i);need(std::isfinite(l)&&std::isfinite(r),"stereo filter finite");left+=l*l;right+=r*r;}}need(right>.000001,"right-panned source is audible");if(left>right*1e-8){std::cerr<<"Pan leak filter "<<mode<<" source "<<source<<" L/R "<<left/right<<'\n';need(false,"all seven filters and four sources preserve right-pan isolation with character enabled");}}
    // Exercise the original 4x VCO switch and unchanged threshold first.
    const auto oldAlias=sawAlias(false,4),newAlias=sawAlias(true,4);std::cout<<"High saw 4x alias fraction "<<oldAlias[0]<<" -> "<<newAlias[0]<<'\n';need(newAlias[0]<oldAlias[0]*.65&&newAlias[1]>oldAlias[1]*.8,"updated VCO lowers measured alias energy without muting the fundamental");
    bool nativeRelativeGate=true,nativeOnsetGate=true;
    {auto mode=std::make_unique<SpaceInfinityProcessor>();
     if(mode->nativeEdgeQualityRequestedForTesting()){
        // Preserve the original early 4x reference and early native absolute
        // comparisons. At native quality the common settling/transient floor
        // can exceed the oscillator's alias power by orders of magnitude.
        // Compare the same coherent FFT and unchanged relative threshold in
        // steady state as well, after the complete processor has settled.
        // Keep the early values visible; never artificially degrade raw.
        const auto earlyRaw=sawAlias(false,1),earlyClean=sawAlias(true,1);
        const auto postRampRaw=sawAlias(false,1,32,false),postRampClean=sawAlias(true,1,32,false);
        std::cout<<"HQ legacy post-circuit ramp "<<postRampRaw[0]<<" -> "<<postRampClean[0]<<'\n';
        nativeOnsetGate=earlyClean[0]<postRampClean[0]*.25;
        const auto stable4Raw=sawAlias(false,4,192),stable4Clean=sawAlias(true,4,192);
        const auto stableRaw=sawAlias(false,1,192),stableClean=sawAlias(true,1,192);
        need(stable4Clean[0]<stable4Raw[0]*.65&&stable4Clean[1]>stable4Raw[1]*.8,
            "settled legacy VCO alias and fundamental gate");
        for(const auto& native:{earlyRaw,earlyClean})
            need(native[0]<oldAlias[0]*.65&&native[0]<=newAlias[0]&&native[1]>oldAlias[1]*.8&&native[1]>newAlias[1]*.8,
                "early native VCO must beat original raw alias gate, match clean 4x alias quality and preserve fundamental");
        for(const auto& native:{stableRaw,stableClean})
            need(native[0]<stable4Raw[0]*.65&&native[0]<=stable4Clean[0]&&native[1]>stable4Raw[1]*.8&&native[1]>stable4Clean[1]*.8,
                "settled native VCO must beat original raw alias gate, match clean 4x alias quality and preserve fundamental");
        std::cout<<"High saw native early raw/clean "<<earlyRaw[0]<<" -> "<<earlyClean[0]
                 <<", fundamental "<<earlyRaw[1]<<" -> "<<earlyClean[1]<<'\n';
        std::cout<<"High saw settled 4x raw/clean "<<stable4Raw[0]<<" -> "<<stable4Clean[0]
                 <<", native "<<stableRaw[0]<<" -> "<<stableClean[0]
                 <<", fundamental "<<stableRaw[1]<<" -> "<<stableClean[1]<<'\n';
        // Retain the original early native relative gate until actual
        // same-fixture data establishes that the transient is the cause.
        nativeRelativeGate=earlyClean[0]<earlyRaw[0]*.65&&earlyClean[1]>earlyRaw[1]*.8
            &&stableClean[0]<stableRaw[0]*.65&&stableClean[1]>stableRaw[1]*.8;
     }}


    auto p=std::make_unique<SpaceInfinityProcessor>();clean(*p);set(*p,"ampLong",0);set(*p,"padEnvelopeRange",0);set(*p,"attack",.1f);set(*p,"ampHold",.05f);set(*p,"ampDecay",.2f);set(*p,"ampSustain",.4f);set(*p,"release",.1f);EnvelopeView graph(*p,true);graph.setSize(651,150);const auto r=graph.plotBounds();const auto at=juce::Point<float>(r.getX()+r.getWidth()*.1f/1.02f,r.getY());const auto moved=juce::Point<float>(r.getX()+r.getWidth()*.15f/1.02f,r.getY());graph.mouseDown(event(graph,at,at,false));graph.mouseDrag(event(graph,moved,at,true));graph.mouseUp(event(graph,moved,at,true));need(std::abs(get(*p,"attack")-.15f)<.0001,"envelope graph edits real attack time");need(graph.stageReadout(0)=="A 150ms"&&graph.stageReadout(3)=="S 40%","graph stage readout follows actual envelope edit");set(*p,"ampLong",1);need(graph.stageReadout(0)=="A 450ms"&&graph.stageReadout(4)=="R 300ms","graph time includes Long x3 attack and release");set(*p,"ampLong",0);
    for(auto id:{"analogueOscDrift","analogueThermal","analogueFilterSpread","analogueEnvSpread","analogueVoiceSpread","analoguePulseDrift","analogueVCADrive","analogueAsymmetry","analogueMemory","analogueCoupling","ampHold","filterHold","ampAttackCurve","ampDecayCurve","ampReleaseCurve","filterAttackCurve","filterDecayCurve","filterReleaseCurve","osc1Pan","osc2Pan","subPan","noisePan","concertPitch"})need(p->flexibleTargetIndex(id)>=0,"new controls accept macros and LFOs");
    set(*p,"analogueThermal",.7f);set(*p,"ampHold",.037f);set(*p,"filterReleaseCurve",-.3f);set(*p,"osc2Pan",-.8f);set(*p,"concertPitch",442);juce::MemoryBlock saved;p->getStateInformation(saved);auto recalled=std::make_unique<SpaceInfinityProcessor>();recalled->setStateInformation(saved.getData(),int(saved.getSize()));for(auto id:{"analogueThermal","ampHold","filterReleaseCurve","osc2Pan","concertPitch"})need(get(*p,id)==get(*recalled,id),"analogue and envelope settings recall");
    const auto fixtureFolder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityConcertPitch",{},false);fixtureFolder.createDirectory();const auto fixture=fixtureFolder.getChildFile("A440.wav");juce::AudioBuffer<float> sine(1,48000);for(int n=0;n<48000;++n)sine.setSample(0,n,.5f*std::sin(juce::MathConstants<double>::twoPi*440*n/48000));{auto stream=fixture.createOutputStream();juce::WavAudioFormat wav;std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(),48000,1,24,{},0));need(writer!=nullptr,"concert-pitch fixture writer");stream.release();need(writer->writeFromAudioSampleBuffer(sine,0,48000),"concert-pitch fixture samples");}auto tuned=std::make_unique<SpaceInfinityProcessor>();clean(*tuned);need(tuned->importSample(fixture).wasOk(),"concert-pitch fixture import");set(*tuned,"source",3);set(*tuned,"sampleRoot",69);set(*tuned,"sampleLoop",1);set(*tuned,"concertPitch",442);set(*tuned,"routeA",0);tuned->prepareToPlay(48000,128);juce::AudioBuffer<float> tunedAudio(2,128);int firstCross=-1,lastCross=-1,crossings=0;float previous=0;for(int block=0;block<220;++block){juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,69,.8f),0);tuned->processBlock(tunedAudio,midi);for(int n=0;n<128;++n){const float value=tunedAudio.getSample(0,n);if(block>30&&value>=0&&previous<0){const int sample=block*128+n;if(firstCross<0)firstCross=sample;lastCross=sample;++crossings;}previous=value;}}const double pitch=48000.0*(crossings-1)/(lastCross-firstCross);need(std::abs(pitch-442)<.2,"concert A4 tuning applies to sample playback");for(int mode:{1,2}){set(*tuned,"voiceMode",float(mode));set(*tuned,"glideTime",.12f);set(*tuned,"concertPitch",440);tuned->prepareToPlay(48000,128);float prior=0;const auto hz=[&](int blocks,int note){int count=0;for(int block=0;block<blocks;++block){juce::MidiBuffer midi;if(block==0&&note>=0)midi.addEvent(juce::MidiMessage::noteOn(1,note,.8f),0);tuned->processBlock(tunedAudio,midi);for(int n=0;n<128;++n){const float v=tunedAudio.getSample(0,n);if(prior<=0&&v>0)++count;prior=v;}}return count*48000.0/(blocks*128);};hz(80,69);const auto early=hz(8,81);hz(220,-1);const auto late=hz(40,-1);need(early>400&&early<700&&late>820&&late<930,"sample playback supports mono and legato portamento");}if(p->nativeEdgeQualityRequestedForTesting()){
        const auto post=captureCircuitOnsets(false,1,true,0,false,false,&fixture);
        const auto pre=captureCircuitOnsets(true,1,true,0,false,false,&fixture);
        need(post.settled1>1.e-6&&post.audio==pre.audio,"audible sample-only path bit-exact with native onset option");
    }
    fixtureFolder.deleteRecursively();
    auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());editor->setSize(800,760);for(auto name:{"Analogue character","Pre-filter drive","Portamento time","Pitch Wheel","Amp envelope graph","Filter envelope graph","Amp HOLD","Filter HOLD","Oscillator 1 pan","Oscillator 2 pan","Sub pan"})need(find(*editor,name)!=nullptr,"main analogue/envelope controls present");for(bool amp:{true,false}){auto* view=find(*editor,amp?"Amp envelope graph":"Filter envelope graph");need(view&&view->isVisible()&&view->getParentComponent()->isVisible()&&view->getHeight()>=32,"envelope graph visible on main page");const auto before=view->createComponentSnapshot(view->getLocalBounds());set(*p,amp?"attack":"filterAttack",.7f);set(*p,amp?"ampSustain":"filterSustain",.2f);const auto after=view->createComponentSnapshot(view->getLocalBounds());int changed=0;for(int y=0;y<before.getHeight();++y)for(int x=0;x<before.getWidth();++x)if(before.getPixelAt(x,y)!=after.getPixelAt(x,y))++changed;need(changed>20,"main envelope drawing follows knob parameters");} 
    p->suiteFx().addEffect(2);p->suiteFx().addEffect(10);
    auto effects=p->suiteFx().order();
    need(effects.size()==2,"modern space effects present");
    p->suiteFx().moveEffect(effects[1].first,0);
    need(p->suiteFx().order().front().second==10,"modern reverb moves before convolver");
    {
        StudioRack rack(*p);
        rack.setLookAndFeel(&editor->getLookAndFeel());
        rack.setSize(900,780);
        juce::Timer::callPendingTimersSynchronously();
        const auto folder=juce::File::getCurrentWorkingDirectory().getChildFile("audition");
        folder.createDirectory();
        auto file=folder.getChildFile("FX-Spaces.png");file.deleteFile();
        auto stream=file.createOutputStream();
        need(stream&&juce::PNGImageFormat{}.writeImageToStream(rack.createComponentSnapshot(rack.getLocalBounds()),*stream),"modern space FX preview saved");
        rack.setLookAndFeel(nullptr);
    }
    ExtendedPanel panel(*p);juce::TabbedComponent* tabs=nullptr;for(auto* child:panel.getChildren())if(auto* t=dynamic_cast<juce::TabbedComponent*>(child))tabs=t;need(tabs!=nullptr,"engine tabs available");need(tabs->getTabNames()==juce::StringArray{"EXPRESSION","WAVETABLE","ANALOG LAB","PITCH","SIGNATURE"},"only unique advanced engine tabs remain");need(find(panel,"Amp envelope graph")==nullptr&&find(panel,"Filter envelope graph")==nullptr,"envelope graphs have one location on main");panel.selectTab(7);for(const auto* pitch:{"MIDI BEND","PITCH VELOCITY","PITCH ENVELOPE","PITCH ATTACK","PITCH DECAY"})need(find(*tabs->getCurrentContentComponent(),pitch)==nullptr,"pitch controls absent from analogue lab");
    {std::function<juce::Button*(juce::Component&,const juce::String&)> button=[&](juce::Component& c,const juce::String& text)->juce::Button*{if(auto* b=dynamic_cast<juce::Button*>(&c))if(b->getButtonText()==text)return b;for(auto* child:c.getChildren())if(auto* found=button(*child,text))return found;return nullptr;};set(*p,"engineMode",1);set(*p,"analogueLabEnabled",0);auto* warm=button(panel,"WARM");need(warm!=nullptr,"audible lab starting preset available");warm->onClick();need(get(*p,"engineMode")==0&&get(*p,"analogueLabEnabled")==1&&get(*p,"analogueLabRange")==1&&get(*p,"labWarmth")>.3f,"warm preset activates real analogue routing and useful drive");panel.setLookAndFeel(&editor->getLookAndFeel());const auto dir=juce::File::getCurrentWorkingDirectory().getChildFile("audition");dir.createDirectory();auto file=dir.getChildFile("Analogue-Lab-061.png");file.deleteFile();auto stream=file.createOutputStream();need(stream&&juce::PNGImageFormat{}.writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds()),*stream),"analogue lab preview");panel.setLookAndFeel(nullptr);auto* neutral=button(panel,"NEUTRAL");need(neutral!=nullptr,"neutral lab reset available");neutral->onClick();need(get(*p,"labWarmth")==0&&get(*p,"labMovement")==0&&get(*p,"labVariation")==0,"neutral starting point clears colour");}
    {auto signal=std::make_unique<SpaceInfinityProcessor>();clean(*signal);set(*signal,"routeA",0);set(*signal,"gain",.8f);signal->prepareToPlay(48000,128);auto badge=std::unique_ptr<juce::AudioProcessorEditor>(signal->createEditor());badge->setSize(1280,840);const juce::Rectangle<int> crop(540,12,202,58);const auto idle=badge->createComponentSnapshot(crop);juce::AudioBuffer<float> output(2,128);for(int block=0;block<45;++block){juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,60,.9f),0);signal->processBlock(output,midi);}need(output.getMagnitude(0,output.getNumSamples())>.001f,"logo fixture has actual output");for(int frame=0;frame<12;++frame){juce::MidiBuffer midi;signal->processBlock(output,midi);juce::Thread::sleep(35);juce::Timer::callPendingTimersSynchronously();}const auto lit=badge->createComponentSnapshot(crop);int changed=0;for(int y=0;y<idle.getHeight();++y)for(int x=0;x<idle.getWidth();++x)if(idle.getPixelAt(x,y)!=lit.getPixelAt(x,y))++changed;need(changed>100,"actual output illuminates inside logo");const auto folder=juce::File::getCurrentWorkingDirectory().getChildFile("audition");for(int frame=0;frame<2;++frame){auto file=folder.getChildFile(frame?"Logo-Active.png":"Logo-Idle.png");file.deleteFile();auto stream=file.createOutputStream();need(stream&&juce::PNGImageFormat{}.writeImageToStream(frame?lit:idle,*stream),"logo light preview saved");}set(*signal,"gain",0);for(int block=0;block<40;++block){juce::MidiBuffer midi;signal->processBlock(output,midi);}for(int frame=0;frame<40;++frame){juce::Thread::sleep(35);juce::Timer::callPendingTimersSynchronously();}const auto silent=badge->createComponentSnapshot(crop);int residual=0;for(int y=0;y<idle.getHeight();++y)for(int x=0;x<idle.getWidth();++x)if(idle.getPixelAt(x,y)!=silent.getPixelAt(x,y))++residual;need(residual<10,"muted held notes fade logo back to idle");}
    auto old=p->state.copyState();for(int i=old.getNumChildren();--i>=0;){const auto id=old.getChild(i).getProperty("id").toString();if(id=="cleanVCO"||id=="analogueLabEnabled"||id=="stereoFilterUpgrade"||id=="concertPitch"||id.endsWith("Pan")||id.endsWith("Hold")||id.endsWith("Curve")||id.startsWith("analogueOsc")||id.startsWith("analogueThermal")||id.startsWith("analogueFilterSpread")||id.startsWith("analogueEnvSpread")||id.startsWith("analogueVoiceSpread")||id.startsWith("analoguePulse")||id.startsWith("analogueVCA")||id.startsWith("analogueAsymmetry")||id.startsWith("analogueMemory")||id.startsWith("analogueCoupling"))old.removeChild(i,nullptr);}juce::MemoryBlock oldData;juce::AudioProcessor::copyXmlToBinary(*old.createXml(),oldData);recalled->setStateInformation(oldData.getData(),int(oldData.getSize()));need(get(*recalled,"cleanVCO")==0&&get(*recalled,"analogueLabEnabled")==0&&get(*recalled,"stereoFilterUpgrade")==0&&get(*recalled,"ampHold")==0&&get(*recalled,"osc2Pan")==0&&get(*recalled,"concertPitch")==440,"old presets retain legacy defaults");
    if(p->nativeEdgeQualityRequestedForTesting())testCircuitOnsets();
    need(nativeRelativeGate,"native raw/clean VCO distinction does not meet original relative alias and fundamental gate");
    need(nativeOnsetGate,"native pre-circuit ramp removes early settling floor");
    std::cout<<"Analogue expansion: hold/curves, zero-colour bypass, VCA audio, stability/silence, all six stereo filters/four source pans, interactive envelopes, modulation targets and old/new recall passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Analogue expansion failure: "<<e.what()<<'\n';return 124;}}
