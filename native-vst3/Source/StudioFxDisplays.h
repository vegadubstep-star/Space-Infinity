#pragma once
#include "PluginProcessor.h"
#include "HardwareTheme.h"

// The same time-domain presentation as SpaceStack's Focus.inc: stereo repeat
// stems, a shaded decay target and a framed impulse. These views bind to the
// preset engine's own parameters, never to a second copy of the effect.
namespace studiofx {
inline bool onScreen(juce::Component& component){
    if(!component.isShowing())return false;
    for(auto* parent=component.getParentComponent();parent;parent=parent->getParentComponent())if(auto* viewport=dynamic_cast<juce::Viewport*>(parent))if(!component.getLocalBounds().intersects(component.getLocalArea(viewport,viewport->getLocalBounds())))return false;
    return true;
}
class Display : public juce::Component,public juce::SettableTooltipClient,private juce::Timer {
public:
    explicit Display(SpaceInfinityProcessor& p):processor(p){startTimerHz(25);}
    ~Display() override {finish();}
    void mouseDown(const juce::MouseEvent& e) override {
        finish();if(e.mods.isPopupMenu())return;
        for(const auto& id:gestureIds){auto* p=processor.state.getParameter(id);p->beginChangeGesture();origins.push_back(p->getValue());}
        dragging=true;
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(!dragging)return;
        const float scale=e.mods.isShiftDown()?.0006f:.003f;
        for(size_t i=0;i<origins.size();++i){const float movement=i==0?-float(e.getDistanceFromDragStartY()):float(e.getDistanceFromDragStartX());processor.state.getParameter(gestureIds[int(i)])->setValueNotifyingHost(juce::jlimit(0.f,1.f,origins[i]+movement*scale));}repaint();
    }
    void mouseUp(const juce::MouseEvent&) override {finish();}
protected:
    SpaceInfinityProcessor& processor;juce::StringArray gestureIds;
    const juce::Colour blue{0xff84ceff},teal{0xff82c7bc};
    float value(const char* id) const {return processor.state.getRawParameterValue(id)->load();}
    juce::Rectangle<float> frame(juce::Graphics& g,const juce::String& title){
        const auto bounds=getLocalBounds().toFloat().reduced(1);HardwareTheme::display(g,bounds);
        g.setFont(instrument::heading(10));g.setColour(juce::Colour(0xffe8dfd0));g.drawText(title,getLocalBounds().reduced(10).withHeight(18),juce::Justification::centredLeft);
        const auto r=bounds.reduced(12,30).withTrimmedBottom(1);
        g.setColour(juce::Colour(0xff24282d));for(int i=0;i<=6;++i)g.drawVerticalLine(juce::roundToInt(r.getX()+r.getWidth()*i/6),r.getY(),r.getBottom());return r;
    }
    void footer(juce::Graphics& g,const juce::String& text){g.setColour(juce::Colour(0xffbbc8d3));g.setFont(instrument::digital(9));g.drawText(text,getLocalBounds().reduced(9,0).removeFromBottom(23),juce::Justification::centredLeft);}
    void glow(juce::Graphics& g,const juce::Path& curve,juce::Colour c){g.setColour(c.withAlpha(.12f));g.strokePath(curve,juce::PathStrokeType(5));g.setColour(c);g.strokePath(curve,juce::PathStrokeType(1.5f));}
private:
    bool dragging=false;std::vector<float> origins;
    void timerCallback() override {if(onScreen(*this))repaint();}
    void finish(){if(dragging)for(const auto& id:gestureIds)processor.state.getParameter(id)->endChangeGesture();origins.clear();dragging=false;}
};
class DelayDisplay final : public Display {
public:
    explicit DelayDisplay(SpaceInfinityProcessor& p):Display(p){gestureIds.add("delayFeedback");setName("Repeat timing display");setTooltip("Drag an L or R repeat dot left/right for its channel time. Synced times snap to straight, dotted and triplet values. Alt: free milliseconds. Shift: fine. Drag empty space vertically for Feedback.");}
    ~DelayDisplay()override{endTiming();}
    juce::Point<float> tapPosition(int channel,int repeat=1)const{
        const auto ms=times();const auto r=plot();const double span=displaySpan(ms);double time=pingPong()?ms[0]+(repeat-1)*(ms[0]+ms[1])+(channel?ms[1]:0):repeat*ms[size_t(channel)];const float amplitude=std::pow(value("delayFeedback"),float((pingPong()?2:1)*(repeat-1)));return {r.getX()+float(time/span)*r.getWidth(),r.getY()+r.getHeight()*(channel?.95f:.46f)-r.getHeight()*.26f*amplitude};
    }
    void mouseDown(const juce::MouseEvent& e)override{
        endTiming();if(e.mods.isPopupMenu())return;channel=-1;repeatNumber=1;float distance=100;
        for(int ch=0;ch<2;++ch)for(int n=1;n<=8;++n){const auto at=tapPosition(ch,n);if(!plot().contains(at))continue;const float d=at.getDistanceFrom(e.position);if(d<distance&&d<=10){distance=d;channel=ch;repeatNumber=n;}}
        if(channel<0){Display::mouseDown(e);return;}
        initialTimes=times();frozenSpan=displaySpan(initialTimes);startX=e.x;initialTapX=tapPosition(channel,repeatNumber).x;const bool legacy=value("echoMode")<.5f;const bool wasPingPong=pingPong();timing=true;syncDrag=legacy?value("delaySync")>0:value(channel&&value("echoLink")<.5f?"echoSyncR":"echoSyncL")>0;
        for(const auto* id:timingIds)processor.state.getParameter(id)->beginChangeGesture();
        // Capture effective R time before breaking Link; neither channel jumps
        // when a legacy or linked preset is edited independently.
        if(legacy||value("echoLink")>.5f){for(int ch=0;ch<2;++ch){put(ch?"echoTimeR":"echoTimeL",float(initialTimes[size_t(ch)]*.001));put(ch?"echoSyncR":"echoSyncL",0);put(ch?"echoOffsetR":"echoOffsetL",1);}}
        if(legacy)put("echoMode",wasPingPong?2.f:1.f);put("echoLink",0);setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);repaint();
    }
    void mouseDrag(const juce::MouseEvent& e)override{
        if(!timing){Display::mouseDrag(e);return;}const auto r=plot();const double x=initialTapX+(e.x-startX)*(e.mods.isShiftDown()?.1:1.);const double total=(x-r.getX())/r.getWidth()*frozenSpan;const int own=repeatNumber,other=pingPong()?repeatNumber-1+channel:0;
        const double wanted=juce::jlimit(1.,4000.,(total-other*initialTimes[size_t(1-channel)])/own);const char* timeId=channel?"echoTimeR":"echoTimeL";const char* syncId=channel?"echoSyncR":"echoSyncL";const char* offsetId=channel?"echoOffsetR":"echoOffsetL";
        if(syncDrag&&!e.mods.isAltDown()){
            double error=1.e99;int selected=1;float offset=1;for(int division=1;division<8;++division)for(float multiplier:{1.f,1.5f,2.f/3}){const double ms=60000./processor.hostBpm()*beats[size_t(division)]*multiplier;const double d=std::abs(ms-wanted);if(d<error){error=d;selected=division;offset=multiplier;}}
            put(syncId,float(selected));put(offsetId,offset);
        }else{put(syncId,0);put(offsetId,1);put(timeId,float(wanted*.001));}
        setTooltip(juce::String(channel?"R: ":"L: ")+juce::String(times()[size_t(channel)],1)+" ms");repaint();
    }
    void mouseUp(const juce::MouseEvent& e)override{if(timing)endTiming();else Display::mouseUp(e);}
    void paint(juce::Graphics& g) override {
        const auto r=frame(g,"REPEAT TIMING / DRAG L + R DOTS");const auto ms=times();const double span=displaySpan(ms);
        for(int ch=0;ch<2;++ch){const auto c=ch?teal:blue;g.setColour(c);g.setFont(instrument::digital(10));const float baseline=r.getY()+r.getHeight()*(ch?.95f:.46f),height=r.getHeight()*.26f;
            g.drawText(juce::String(ch?"R  ":"L  ")+juce::String(ms[size_t(ch)],1)+" ms",int(r.getX()),int(baseline-height-19),int(r.getWidth()),17,juce::Justification::centredLeft);
            double t=pingPong()&&ch?ms[1]:0,a=1;for(int i=0;i<32&&a>.012;++i){t+=pingPong()?(i?ms[0]+ms[1]:ms[0]):ms[size_t(ch)];if(t>span)break;const float x=r.getX()+float(t/span)*r.getWidth(),y=baseline-height*float(a);
                if(value("echoShapeMode")>0){const bool right=ch&&value("echoLengthLink")<.5f;const int sync=juce::jlimit(0,7,int(value(right?"echoLengthSyncR":"echoLengthSyncL")));const double length=sync?60000/processor.hostBpm()*beats[size_t(sync)]:1000*value(right?"echoLengthR":"echoLengthL");const float width=float(length/span)*r.getWidth();juce::Path envelope;for(int n=0;n<=40;++n){const float u=n/40.f,edge=juce::jmax(.001f,value("echoSoftness")*.45f),fall=juce::jlimit(0.f,1.f,(1-u)/edge);const float gain=(value("echoShapeMode")==2?std::exp(-6.907755f*u):value("echoShapeMode")==3?juce::jlimit(0.f,1.f,u/(1-edge)):1)*fall;const float px=juce::jmin(r.getRight(),x+width*u),py=baseline-height*float(a)*gain;if(n==0)envelope.startNewSubPath(px,py);else envelope.lineTo(px,py);}g.setColour(c.withAlpha(.5f));g.strokePath(envelope,juce::PathStrokeType(1));g.setColour(c);}
                g.fillRoundedRectangle(x-1,y,2,baseline-y,1);const float radius=i==0?4.f:2.5f;g.fillEllipse(x-radius,y-radius,2*radius,2*radius);a*=std::pow(value("delayFeedback"),pingPong()?2.f:1.f);}
        }
        footer(g,juce::String(pingPong()?"Ping pong":"Stereo")+" / "+juce::String(span*.001,2)+" s / Shift fine / Alt ms");
    }
private:
    inline static constexpr std::array<double,8> beats{0,.0625,.125,.25,.5,1,2,4};
    inline static constexpr std::array<const char*,8> timingIds{"echoMode","echoLink","echoSyncL","echoSyncR","echoTimeL","echoTimeR","echoOffsetL","echoOffsetR"};
    bool timing=false,syncDrag=false;int channel=-1,repeatNumber=1;double frozenSpan=4000,startX=0,initialTapX=0;std::array<double,2> initialTimes{};
    juce::Rectangle<float> plot()const{return getLocalBounds().toFloat().reduced(1).reduced(12,30).withTrimmedBottom(1);}
    bool pingPong()const{return value("echoMode")<.5f?value("delayMode")>=1:value("echoMode")>1.5f;}
    std::array<double,2> times()const{std::array<double,2> ms{};const bool legacy=value("echoMode")<.5f,linked=value("echoLink")>.5f;if(legacy){constexpr double oldBeats[]{0,.25,.5,.75,1};const int sync=juce::jlimit(0,4,int(value("delaySync")));ms[0]=1000*(sync?60/processor.hostBpm()*oldBeats[sync]:value("delayTime"));ms[1]=ms[0]*(pingPong()?1:.75);}else for(int ch=0;ch<2;++ch){const bool right=ch&&!linked;const int sync=juce::jlimit(0,7,int(value(right?"echoSyncR":"echoSyncL")));ms[size_t(ch)]=juce::jlimit(1.,4000.,1000*(sync?60/processor.hostBpm()*beats[size_t(sync)]:value(right?"echoTimeR":"echoTimeL"))*value(right?"echoOffsetR":"echoOffsetL"));}return ms;}
    double displaySpan(const std::array<double,2>& ms)const{if(timing)return frozenSpan;const double bar=240000./processor.hostBpm();return juce::jmax(2*bar,std::ceil(4.2*juce::jmax(ms[0],ms[1])/bar)*bar);}
    void put(const char* id,float v){auto* p=processor.state.getParameter(id);p->setValueNotifyingHost(p->convertTo0to1(v));}
    void endTiming(){if(timing)for(const auto* id:timingIds)processor.state.getParameter(id)->endChangeGesture();timing=false;setMouseCursor(juce::MouseCursor::NormalCursor);}
};
class ReverbDisplay final : public Display {
public:
    explicit ReverbDisplay(SpaceInfinityProcessor& p):Display(p){gestureIds={"reverbSize","reverbDamping"};setName("Reverb decay display");setTooltip("Decay target — drag vertically for Size, horizontally for Damping. Shift: fine. The time is an estimate of the current room feedback, not a measured audio tail.");}
    void paint(juce::Graphics& g) override {
        const auto r=frame(g,"DECAY TARGET");const int space=juce::jlimit(0,2,int(value("reverbSpace")));constexpr float offset[]{-.36f,0,.17f};
        const double feedback=.7+.28*juce::jlimit(0.f,1.f,value("reverbSize")+offset[space]);const double decay=.0315*std::log(.001)/std::log(feedback);
        juce::Path curve,damped;for(int i=0;i<=240;++i){const float t=float(i)/240,x=r.getX()+t*r.getWidth();const float y=r.getBottom()-float(std::pow(.001,t))*r.getHeight();const float hi=r.getBottom()-float(std::pow(.001,t*(1+value("reverbDamping")*2)))*r.getHeight();if(!i){curve.startNewSubPath(x,y);damped.startNewSubPath(x,hi);}else{curve.lineTo(x,y);damped.lineTo(x,hi);}}
        auto fill=curve;fill.lineTo(r.getBottomRight());fill.lineTo(r.getBottomLeft());fill.closeSubPath();g.setGradientFill(juce::ColourGradient(juce::Colour(0x996dc7ff),0,r.getY(),juce::Colour(0x225b63d3),0,r.getBottom(),false));g.fillPath(fill);glow(g,curve,teal);g.setColour(blue.withAlpha(.6f));g.strokePath(damped,juce::PathStrokeType(1));
        footer(g,juce::StringArray{"Room","Plate","Hall"}[space]+"  /  ~"+juce::String(decay,2)+" s  /  HF decay");
    }
};
class ImpulseDisplay final : public Display {
public:
    explicit ImpulseDisplay(SpaceInfinityProcessor& p):Display(p){setName("Convolver impulse display");setTooltip("Prepared impulse waveform — includes Size, Attack, Decay, Reverse, Minimum Phase and pre-delay. Imported audio is saved with the preset.");}
    void paint(juce::Graphics& g) override {
        const auto r=frame(g,processor.impulseBuilding()?"PREPARING IMPULSE...":processor.impulseName());const auto data=processor.impulseView();float peak=0;for(float a:data)peak=juce::jmax(peak,a);
        g.setColour(blue.withAlpha(.23f));g.drawHorizontalLine(juce::roundToInt(r.getCentreY()),r.getX(),r.getRight());
        if(peak>0){juce::Path wave;for(int i=0;i<512;++i){const float x=r.getX()+r.getWidth()*i/511,y=r.getCentreY()-r.getHeight()*.47f*data[size_t(i)]/peak;if(i)wave.lineTo(x,y);else wave.startNewSubPath(x,y);}for(int i=511;i>=0;--i)wave.lineTo(r.getX()+r.getWidth()*i/511,r.getCentreY()+r.getHeight()*.47f*data[size_t(i)]/peak);wave.closeSubPath();g.setGradientFill(juce::ColourGradient(blue.withAlpha(.75f),0,r.getY(),teal.withAlpha(.3f),0,r.getBottom(),false));g.fillPath(wave);g.setColour(blue);g.strokePath(wave,juce::PathStrokeType(.7f));}
        footer(g,"0 ms                         "+juce::String(processor.impulseSeconds(),2)+" s");
    }
};
class StereoDisplay final : public juce::Component,public juce::SettableTooltipClient,private juce::Timer {
public:
    StereoDisplay(SpaceInfinityProcessor& p,int stage):processor(p),index(stage){setName(stage==4?"Chorus modulation display":stage==5?"Flanger modulation display":"Phaser modulation display");setTooltip("L/R modulation guide from the current effect settings. Rate controls marker speed, depth controls the curve height. Double-click for the live stereo phase analyser; double-click again to return.");startTimerHz(25);}
    ~StereoDisplay() override {watch(false);}
    void mouseDoubleClick(const juce::MouseEvent&)override{phaseView=!phaseView;watch(phaseView&&onScreen(*this));repaint();}
    void paint(juce::Graphics& g) override {
        if(phaseView){paintScope(g);return;}
        HardwareTheme::display(g,getLocalBounds().toFloat().reduced(1));
        const auto r=getLocalBounds().toFloat().reduced(16,31);const auto settings=motion();
        g.setFont(instrument::heading(10));g.setColour(juce::Colour(0xffe2edf9));g.drawText("L / R MODULATION",10,8,getWidth()-20,16,juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff29343d));for(int n=0;n<=4;++n)g.drawVerticalLine(int(r.getX()+r.getWidth()*n/4),r.getY(),r.getBottom());
        for(int channel=0;channel<2;++channel){const auto colour=juce::Colour(channel?0xffd598ff:0xff7cdcff);const float centre=r.getY()+r.getHeight()*(channel?.77f:.27f),height=r.getHeight()*.19f;
            g.setColour(juce::Colour(0xff35444f));g.drawHorizontalLine(int(centre),r.getX(),r.getRight());
            auto y=[&](double t){double wave=std::sin(juce::MathConstants<double>::twoPi*(t+channel*settings.offset));if(settings.dimension)wave=(channel?-1:1)*(.8*std::sin(juce::MathConstants<double>::twoPi*t)+.2*std::sin(juce::MathConstants<double>::twoPi*t*(.77+.031/settings.rate)));return centre-height*settings.depth*float(wave);};
            juce::Path curve;for(int i=0;i<=240;++i){const float x=r.getX()+r.getWidth()*i/240,yy=y(i/240.);if(i)curve.lineTo(x,yy);else curve.startNewSubPath(x,yy);}
            g.setColour(colour.withAlpha(.13f));g.strokePath(curve,juce::PathStrokeType(5));g.setColour(colour);g.strokePath(curve,juce::PathStrokeType(1.7f));const float x=r.getX()+r.getWidth()*float(phase);g.fillEllipse(x-3,y(phase)-3,6,6);g.setFont(instrument::digital(9));g.drawText(channel?"R":"L",int(r.getX()),int(centre-height-14),18,14,juce::Justification::centredLeft);
        }
        g.setColour(juce::Colour(0xffbbc8d3));g.setFont(instrument::digital(9));g.drawText(juce::String(settings.rate,2)+" Hz  /  "+juce::String(1/settings.rate,2)+" s cycle",10,getHeight()-24,getWidth()-20,18,juce::Justification::centredLeft);
    }
    void paintScope(juce::Graphics& g) {
        HardwareTheme::display(g,getLocalBounds().toFloat().reduced(1));const auto r=getLocalBounds().toFloat().reduced(13,29);const auto samples=processor.effectStereoScope(index);
        double ll=0,rr=0,lr=0;float peak=.015f;for(size_t n=0;n<512;++n){const float l=samples[0][n],right=samples[1][n];ll+=l*l;rr+=right*right;lr+=l*right;peak=juce::jmax(peak,std::abs(l-right),std::abs(l+right));}
        g.setColour(juce::Colour(0xff29343d));for(int n=1;n<4;++n){g.drawHorizontalLine(int(r.getY()+r.getHeight()*n/4),r.getX(),r.getRight());g.drawVerticalLine(int(r.getX()+r.getWidth()*n/4),r.getY(),r.getBottom());}
        juce::Path trace;const float radius=juce::jmin(r.getWidth()*.42f,r.getHeight()*.46f);for(size_t n=0;n<512;++n){const float l=samples[0][n],right=samples[1][n];const float x=r.getCentreX()+radius*(right-l)/peak,y=r.getCentreY()-radius*(l+right)/peak;if(n)trace.lineTo(x,y);else trace.startNewSubPath(x,y);}
        g.setColour(juce::Colour(0x3385afff));g.strokePath(trace,juce::PathStrokeType(4));g.setColour(juce::Colour(0xff85ddff));g.strokePath(trace,juce::PathStrokeType(1));g.setFont(instrument::heading(10));g.setColour(juce::Colour(0xffe2edf9));g.drawText("STEREO OUTPUT",10,8,getWidth()-20,16,juce::Justification::centredLeft);g.setFont(instrument::digital(9));g.drawText("CORRELATION  "+(ll*rr>1e-16?juce::String(lr/std::sqrt(ll*rr),2):juce::String("--")),10,getHeight()-24,getWidth()-20,18,juce::Justification::centredLeft);
    }
private:
    SpaceInfinityProcessor& processor;int index;bool watching=false,phaseView=false;double phase=0,lastTick=juce::Time::getMillisecondCounterHiRes();
    struct Motion{double rate=.25;float depth=0,offset=0;bool dimension=false;};
    Motion motion()const{const auto value=[&](const char* id){return processor.effectiveParameter(id);};Motion result;
        if(index==4&&value("chorusEngine")>.5f){const int mode=juce::jlimit(0,3,int(value("dimensionMode")));constexpr double rates[]{.25,.4,.55,.7};constexpr float depths[]{.6f,1,1.5f,2.2f};result.rate=rates[mode];result.depth=depths[mode]/2.2f;result.dimension=true;}
        else if(index==6){result.rate=juce::jmax(.01f,value("phaserRate"));result.depth=value("phaserDepth");}
        else{result.rate=juce::jmax(.01f,value(index==4?"chorusRate":"flangerRate"));result.depth=value(index==4?"chorusDepth":"flangerDepth");result.offset=index==5&&value("flangerMode")>.5f?value("flangerStereo")/360:0;}
        return result;
    }
    void watch(bool on){if(watching!=on){processor.watchEffectScope(index,on);watching=on;}}
    void timerCallback() override {const auto now=juce::Time::getMillisecondCounterHiRes();const double elapsed=juce::jlimit(0.,.1,(now-lastTick)*.001);lastTick=now;const bool visible=onScreen(*this);watch(visible&&phaseView);if(!visible)return;if(processor.effectiveParameter(index==4?"chorusEnabled":index==5?"flangerEnabled":"phaserEnabled")>.5f){phase+=elapsed*motion().rate;phase-=std::floor(phase);}repaint();}
};
}
