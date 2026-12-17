#pragma once
#include "WorkflowControls.h"
#include "HardwareTheme.h"
#include "GraphReadout.h"
#include "EnvelopeTimeline.h"
class EnvelopeView:public juce::Component,public juce::SettableTooltipClient {
    SpaceInfinityProcessor& p;bool amp,panelStyle=false;int drag=-1,bend=-1;float startCurve=0;double fixedTotal=0;juce::StringArray gestures;
    mutable infinity::EnvelopeTimeline timeline;mutable juce::String timelinePreset;
    juce::Point<float> dragOrigin;std::array<float,5> dragValues{};
    inline static std::array<float,5> copiedValues{};inline static bool hasCopy=false;
    void applyValues(const std::array<float,5>& v){finish();if(amp)set("ampTimed",1);for(int i=0;i<5;++i){begin(id(i));set(id(i),v[size_t(i)]/((i==0||i==4)?scale():1));}finish();repaint();}
    struct Snapshot {std::array<float,5> stages;std::array<float,3> contours;float timed;Snapshot():stages{},contours{},timed(0){}};
    std::vector<Snapshot> undos,redos;Snapshot beforeDrag;juce::String historyKey;inline static Snapshot copiedEnvelope;inline static bool hasEnvelopeCopy=false;
    Snapshot snapshot()const{Snapshot s;s.stages=values();for(int i=0;i<3;++i)s.contours[size_t(i)]=get(curveId(i));s.timed=amp?get("ampTimed"):0;return s;}
    void syncHistory(){const auto key=p.selectedPresetKey();if(historyKey!=key){historyKey=key;undos.clear();redos.clear();}}
    void checkpoint(){syncHistory();undos.push_back(snapshot());if(undos.size()>32)undos.erase(undos.begin());redos.clear();}
    void restore(const Snapshot& s){applyValues(s.stages);for(int i=0;i<3;++i){begin(curveId(i));set(curveId(i),s.contours[size_t(i)]);}if(amp){begin("ampTimed");set("ampTimed",s.timed);}finish();repaint();}
    void showMenu(){juce::PopupMenu menu;menu.addItem(1,"Copy AHDSR");menu.addItem(2,"Paste AHDSR",hasCopy);menu.addItem(9,"Copy envelope and contours");menu.addItem(10,"Paste envelope and contours",hasEnvelopeCopy);menu.addSeparator();menu.addItem(11,"Undo envelope edit",!undos.empty());menu.addItem(12,"Redo envelope edit",!redos.empty());menu.addSeparator();menu.addItem(3,"Tight pluck");menu.addItem(4,"Punchy lead");menu.addItem(5,"Smooth sustained lead");menu.addItem(6,"Slow pad");menu.addItem(7,"Organ / gate");menu.addSeparator();menu.addItem(14,"Halve all stage times");menu.addItem(15,"Double all stage times");menu.addItem(16,"Decay to an eighth note");menu.addItem(17,"Release to an eighth note");menu.addItem(18,"Copy time / level readout");menu.addItem(19,"Fit time axis");juce::PopupMenu resets;const char* names[]{"Attack","Hold","Decay","Sustain","Release"};for(int i=0;i<5;++i)resets.addItem(20+i,names[i]);resets.addItem(13,"All stages and contours");menu.addSubMenu("Reset to defaults",resets);menu.addItem(8,"Straight contours");juce::Component::SafePointer<EnvelopeView> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe](int action){if(safe&&action)safe->performAction(action);});}
    juce::String id(int n)const{const char* a[]{"attack","ampHold","ampDecay","ampSustain","release"};const char* f[]{"filterAttack","filterHold","filterDecay","filterSustain","filterRelease"};return amp?a[n]:f[n];}
    juce::String curveId(int n)const{return juce::String(amp?"amp":"filter")+(n==0?"AttackCurve":n==1?"DecayCurve":"ReleaseCurve");}
    float get(const juce::String& key)const{return p.state.getRawParameterValue(key)->load();}
    float scale()const{return p.envelopeTimeScale(amp);}
    std::array<float,5> values()const{return {get(id(0))*scale(),get(id(1)),get(id(2)),get(id(3)),get(id(4))*scale()};}
    juce::Rectangle<float> graph()const{auto r=graphui::plot(getLocalBounds());if(!panelStyle&&getHeight()>=80)r=r.withTrimmedTop(12);return r;}
    double total()const{
        if(fixedTotal>0)return fixedTotal;
        const auto preset=p.selectedPresetKey();
        if(timelinePreset!=preset){timelinePreset=preset;timeline.reset();}
        const auto v=values();
        return timeline.span(double(v[0]+v[1]+v[2]+v[4]+.4f),.5);
    }
    juce::Point<float> point(int n)const{const auto v=values();const float times[]{0,v[0],v[0]+v[1],v[0]+v[1]+v[2],v[0]+v[1]+v[2]+.4f,v[0]+v[1]+v[2]+.4f+v[4]},levels[]{0,1,1,v[3],v[3],0};const auto r=graph();return {r.getX()+float(times[n]/total())*r.getWidth(),r.getBottom()-levels[n]*r.getHeight()};}
    int segment(float x)const {if(x<point(1).x)return 0;if(x<point(3).x&&x>=point(2).x)return 1;if(x>=point(4).x)return 2;return -1;}
    void begin(const juce::String& key){if(!gestures.contains(key)){p.state.getParameter(key)->beginChangeGesture();gestures.add(key);}}
    void set(const juce::String& key,float v){auto* a=p.state.getParameter(key);a->setValueNotifyingHost(a->convertTo0to1(v));}
    void finish(){for(const auto& key:gestures)p.state.getParameter(key)->endChangeGesture();gestures.clear();drag=bend=-1;fixedTotal=0;}
public:
    void performAction(int action){syncHistory();if(action==19){timeline.reset();repaint();return;}if(action==1){copiedValues=values();hasCopy=true;return;}if(action==9){copiedEnvelope=snapshot();hasEnvelopeCopy=true;return;}if(action==18){juce::StringArray fields;for(int i=0;i<5;++i)fields.add(stageReadout(i));juce::SystemClipboard::copyTextToClipboard(fields.joinIntoString(" / "));return;}if(action==11||action==12){auto& from=action==11?undos:redos;auto& to=action==11?redos:undos;if(!from.empty()){to.push_back(snapshot());const auto s=from.back();from.pop_back();restore(s);}return;}if((action==2&&!hasCopy)||(action==10&&!hasEnvelopeCopy))return;checkpoint();
        if(action==2)applyValues(copiedValues);else if(action==10){restore(copiedEnvelope);if(amp){begin("ampTimed");set("ampTimed",1);finish();}}else if(action==3)applyValues({.001f,0,.18f,0,.08f});else if(action==4)applyValues({.001f,.015f,.22f,.7f,.12f});else if(action==5)applyValues({.01f,0,.35f,.8f,.25f});else if(action==6)applyValues({.8f,.05f,1.2f,.85f,2.f});else if(action==7)applyValues({.001f,0,.01f,1.f,.015f});else if(action==8){for(int i=0;i<3;++i){begin(curveId(i));set(curveId(i),get("analogueUpgrade")>.5f?0:.5f);}finish();}
        else if(action==14||action==15){auto v=values();for(int i:{0,1,2,4})v[size_t(i)]*=action==14?.5f:2.f;applyValues(v);}else if(action==16||action==17){auto v=values();v[size_t(action==16?2:4)]=float(30/p.hostBpm());applyValues(v);}else if(action==13||action>=20){auto v=values();for(int i=0;i<5;++i)if(action==13||i==action-20){auto* a=p.state.getParameter(id(i));v[size_t(i)]=a->convertFrom0to1(a->getDefaultValue())*((i==0||i==4)?scale():1);}applyValues(v);if(action==13){for(int i=0;i<3;++i){auto* a=p.state.getParameter(curveId(i));begin(curveId(i));set(curveId(i),a->convertFrom0to1(a->getDefaultValue()));}finish();}}repaint();}
    bool keyPressed(const juce::KeyPress& key)override{const int code=key.getKeyCode();if(code==juce::KeyPress::escapeKey&&(drag>=0||bend>=0)){restore(beforeDrag);if(!undos.empty())undos.pop_back();return true;}if(key.getModifiers().isCommandDown()){if(code=='Z'){performAction(key.getModifiers().isShiftDown()?12:11);return true;}if(code=='Y'){performAction(12);return true;}if(code=='C'){performAction(9);return true;}if(code=='V'){performAction(10);return true;}}if(code==juce::KeyPress::deleteKey){performAction(13);return true;}return false;}
    void setPanelStyle(bool value){panelStyle=value;repaint();}
    juce::Rectangle<float> plotBounds()const{return graph();}
    juce::String stageReadout(int stage)const{const auto v=values();const char* names[]{"A ","H ","D ","S ","R "};return juce::String(names[stage])+(stage==3?graphui::number(v[3]*100)+"%":graphui::time(v[size_t(stage)]));}
    void mouseMove(const juce::MouseEvent&)override{setTooltip("Attack "+stageReadout(0).substring(2)+", Hold "+stageReadout(1).substring(2)+", Decay "+stageReadout(2).substring(2)+", Sustain "+stageReadout(3).substring(2)+" (held until note-off), Release "+stageReadout(4).substring(2));}
    EnvelopeView(SpaceInfinityProcessor& processor,bool isAmp):p(processor),amp(isAmp){setName(amp?"Amp envelope graph":"Filter envelope graph");setMouseCursor(juce::MouseCursor::CrosshairCursor);setWantsKeyboardFocus(true);}
    ~EnvelopeView()override{finish();}
    void paint(juce::Graphics& g)override {
        const auto r=graph();g.fillAll(juce::Colour(0xff191c1e));HardwareTheme::display(g,r);g.setColour(juce::Colour(0xff363b40));for(int i=1;i<8;++i)g.drawVerticalLine(int(r.getX()+r.getWidth()*i/8),r.getY(),r.getBottom());
        g.setColour(juce::Colour(0xff30363c));g.drawHorizontalLine(juce::roundToInt(r.getCentreY()),r.getX(),r.getRight());
        const auto hold=juce::Rectangle<float>(point(1).x,r.getY(),juce::jmax(0.0f,point(2).x-point(1).x),r.getHeight());
        const auto decay=juce::Rectangle<float>(point(2).x,r.getY(),juce::jmax(0.0f,point(3).x-point(2).x),r.getHeight());
        g.setColour(juce::Colour(0x2262b8e7));g.fillRect(hold);g.setColour(juce::Colour(0x2288d5ff));g.fillRect(decay);
        g.setColour(juce::Colour(0xff88d5ff));g.drawVerticalLine(juce::roundToInt(point(2).x),r.getY(),r.getBottom());g.setColour(juce::Colour(0xff88d5ff));g.drawVerticalLine(juce::roundToInt(point(3).x),r.getY(),r.getBottom());
        const auto v=values();const float base=get("analogueUpgrade")>.5f?0:-.5f;
        const float signature=get("source")<.5f&&get("engineMode")<.5f?get("signatureVoicing"):0.f;juce::Path path;path.startNewSubPath(point(0));
        for(int n=0;n<5;++n){const auto a=point(n),b=point(n+1);for(int i=1;i<=40;++i){const float x=float(i)/40;const int c=n==0?0:n==2?1:n==4?2:-1;const float t=c>=0?AnalogueEnvelope::charge(x,infinity::signatureCurve(get(curveId(c)),base,signature,c,amp)):x;path.lineTo(a.x+(b.x-a.x)*x,a.y+(b.y-a.y)*t);}}
        auto fill=path;fill.lineTo(point(5));fill.lineTo(r.getBottomLeft());fill.closeSubPath();g.setGradientFill(juce::ColourGradient(juce::Colour(0x5588d5ff),0,r.getY(),juce::Colour(0x1088d5ff),0,r.getBottom(),false));g.fillPath(fill);HardwareTheme::signalTrace(g,path,r);for(int n:{1,2,3,5}){const auto pt=point(n);g.setColour(juce::Colour(0xff0f1112));g.fillEllipse(pt.x-4,pt.y-4,8,8);g.setColour(juce::Colour(0xffceeeff));g.fillEllipse(pt.x-2.6f,pt.y-2.6f,5.2f,5.2f);}graphui::levels(g,r);
        // Sustain is a held stage, not a fixed 400 ms note duration. Report
        // the actual per-stage values instead of labelling that visual spacer.
        g.setFont(instrument::digital(9));g.setColour(juce::Colour(0xffb5c9d4));const float cell=r.getWidth()/5;
        for(int stage=0;stage<5;++stage)g.drawText(stageReadout(stage),juce::Rectangle<float>(r.getX()+stage*cell,r.getBottom()+3,cell,10),juce::Justification::centred);
        if(!panelStyle&&getHeight()>=80){g.setFont(instrument::heading(10));g.drawText(amp?"AMP / SUSTAIN HELD UNTIL NOTE-OFF":"FILTER / SUSTAIN HELD UNTIL NOTE-OFF",getLocalBounds().reduced(7).withHeight(12),juce::Justification::centredLeft);}
        juce::ignoreUnused(v);
    }
    void mouseDown(const juce::MouseEvent& e)override {
        finish();if(e.mods.isPopupMenu()){showMenu();return;}
        if(!graph().expanded(4).contains(e.position))return;beforeDrag=snapshot();checkpoint();fixedTotal=total();dragValues=values();dragOrigin=e.position;if(amp)set("ampTimed",1);float distance=11;for(int n:{1,2,3,5})if(e.position.getDistanceFrom(point(n))<distance){distance=e.position.getDistanceFrom(point(n));drag=n;}if(drag>=0){dragOrigin=point(drag);begin(id(drag==1?0:drag==2?1:drag==3?2:4));if(drag==3)begin(id(3));}else {bend=segment(e.position.x);if(bend>=0){startCurve=get(curveId(bend));begin(curveId(bend));}}mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent& e)override {if(drag<0&&bend<0)return;const auto v=dragValues;const auto r=graph();const float factor=e.mods.isShiftDown()?.1f:1.f;const auto pos=dragOrigin+juce::Point<float>(float(e.getDistanceFromDragStartX()),float(e.getDistanceFromDragStartY()))*factor;const float seconds=juce::jlimit(0.0f,float(fixedTotal),(pos.x-r.getX())/r.getWidth()*float(fixedTotal));if(drag==1)set(id(0),seconds/scale());else if(drag==2)set(id(1),juce::jmax(0.0f,seconds-v[0]));else if(drag==3){set(id(2),juce::jmax(0.0f,seconds-v[0]-v[1]));set(id(3),juce::jlimit(0.0f,1.0f,1-(pos.y-r.getY())/r.getHeight()));}else if(drag==5)set(id(4),juce::jmax(0.0f,seconds-v[0]-v[1]-v[2]-.4f)/scale());else if(bend>=0)set(curveId(bend),juce::jlimit(-1.0f,1.0f,startCurve-float(e.getDistanceFromDragStartY())/r.getHeight()*2*factor));repaint();}
    void mouseUp(const juce::MouseEvent&)override{finish();repaint();}
};
class EnvelopeContourPanel:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;std::array<EnvelopeView,2> graphs;std::array<ModSlider,6> knobs;std::array<juce::Label,6> labels;std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> bindings;
    void timerCallback()override{for(auto& graph:graphs)graph.repaint();}
public:
    EnvelopeContourPanel(SpaceInfinityProcessor& processor):p(processor),graphs{EnvelopeView(p,true),EnvelopeView(p,false)}{setSize(730,330);for(int row=0;row<2;++row){addAndMakeVisible(graphs[size_t(row)]);graphs[size_t(row)].setBounds(330,8+row*160,390,145);for(int col=0;col<3;++col){const int n=row*3+col;const char* names[]{"ATTACK","DECAY","RELEASE"};const auto id=juce::String(row==0?"amp":"filter")+(col==0?"AttackCurve":col==1?"DecayCurve":"ReleaseCurve");auto& knob=knobs[size_t(n)];knob.initialiseModulation(p,id);knob.setName((row==0?"Amp ":"Filter ")+juce::String(names[col])+" contour");knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,90,20);knob.setBounds(8+col*105,35+row*160,100,100);knob.setMouseDragSensitivity(350);addAndMakeVisible(knob);labels[size_t(n)].setText(names[col],juce::dontSendNotification);labels[size_t(n)].setJustificationType(juce::Justification::centred);labels[size_t(n)].setBounds(8+col*105,10+row*160,100,22);addAndMakeVisible(labels[size_t(n)]);bindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,knob));knob.setDoubleClickReturnValue(true,0);}}startTimerHz(15);}
    ~EnvelopeContourPanel()override{stopTimer();}
};
