#pragma once
#include "TimingReadout.h"
#include "GraphReadout.h"
#include "WorkflowControls.h"
#include "EnvelopeControls.h"
#include "HardwareTheme.h"
#include "LfoPluckTools.h"
class RoutePanel:public juce::Component {
    SpaceInfinityProcessor& p;juce::Viewport view;juce::Component content;std::vector<std::unique_ptr<juce::Component>> controls;std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliders;std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> choices;
public:
    RoutePanel(SpaceInfinityProcessor& processor,int source,bool generic):p(processor){const int count=generic?16:3;setName("Modulation destinations");setOpaque(true);setSize(550,juce::jmin(340,65+count*49));addAndMakeVisible(view);view.setViewedComponent(&content,false);view.setBounds(0,0,getWidth(),getHeight());content.setSize(535,30+count*49);
        auto title=std::make_unique<juce::Label>();title->setText(generic?"Choose what this source controls. Amount sets how much it changes.":"Choose what this performance knob controls, then set Amount.",juce::dontSendNotification);title->setBounds(8,0,520,30);content.addAndMakeVisible(*title);controls.push_back(std::move(title));
        const auto available=p.availableFlexibleTargets();
        for(int slot=0;slot<count;++slot){auto box=std::make_unique<juce::ComboBox>();box->addItem("Unassigned",1);if(generic){for(const auto& item:available)box->addItem(item.second,item.first+2);const int selected=p.flexibleSourceTarget(source,slot);if(selected>=0&&box->indexOfItemId(selected+2)<0)box->addItem("Inactive FX / "+p.flexibleTargets()[selected],selected+2);}else box->addItemList(p.macroTargets(),2);box->setBounds(8,32+slot*49,337,32);auto amount=std::make_unique<PrecisionSlider>();amount->setControlProfile("modDepth","Modulation depth");amount->setSliderStyle(juce::Slider::LinearHorizontal);amount->setTextBoxStyle(juce::Slider::TextBoxRight,false,64,25);amount->setBounds(350,32+slot*49,178,32);
            if(generic){box->setSelectedId(p.flexibleSourceTarget(source,slot)+2,juce::dontSendNotification);box->onChange=[this,source,slot,b=box.get(),a=amount.get()]{p.assignFlexibleSource(source,slot,b->getSelectedId()-2);a->setModulationAmountPrecision(b->getText());};amount->setModulationAmountPrecision(box->getText());const auto id=p.flexibleDepthId(source,slot);sliders.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,*amount));}
            else{box->clear(juce::dontSendNotification);box->addItemList(p.macroTargets(),1);choices.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,p.modulationRouteId(source,slot,false),*box));sliders.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,p.modulationRouteId(source,slot,true),*amount));}
            amount->textFromValueFunction=[](double v){return (v>0?"+":"")+juce::String(v*100,2)+"%";};amount->valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/100;};amount->updateText();content.addAndMakeVisible(*box);content.addAndMakeVisible(*amount);controls.push_back(std::move(box));controls.push_back(std::move(amount));}
    }
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff202429));}
};
namespace curveui {
inline studio::EditableCurve shape(int index){
    studio::EditableCurve curve;
    curve.count=index==0?5:index==1?3:index==4?4:index==6?17:2;
    for(int i=0;i<curve.count;++i){
        float x=float(i)/(curve.count-1),y=0,bend=0;
        if(index==0){y=.5f-.5f*std::cos(x*juce::MathConstants<float>::twoPi);bend=i%2==0?.25f:-.25f;}
        else if(index==1)y=1-std::abs(x*2-1);
        else if(index==2)y=x;
        else if(index==3)y=1-x;
        else if(index==4){x=i==0?0:i==1?.4999f:i==2?.5f:1;y=i<2?1:0;}
        else if(index==5){y=x;bend=-1.0f/3;}
        else y=float(((i*37+11)%17))/16;
        curve.x[size_t(i)]=x;curve.y[size_t(i)]=y;curve.bend[size_t(i)]=bend;
    }
    return curve;
}
inline int shapeIndex(const studio::EditableCurve& curve){
    for(int index=0;index<7;++index){
        const auto candidate=shape(index);if(curve.count!=candidate.count)continue;
        bool matches=true;
        for(int i=0;i<curve.count;++i){const auto n=size_t(i);
            if(std::abs(curve.x[n]-candidate.x[n])>.00001f||std::abs(curve.y[n]-candidate.y[n])>.00001f
                ||(i<curve.count-1&&std::abs(curve.bend[n]-candidate.bend[n])>.00001f)){matches=false;break;}}
        if(matches)return index;
    }
    return -1;
}
}
class CurveEditor:public juce::Component,public juce::SettableTooltipClient {
    SpaceInfinityProcessor& p;
    bool gate,paintMode=false,snapEnabled=false,painting=false;
    int lfo=0,drag=-1,segment=-1,snap=16;
    float startBend=0;
    bool showPosition=false;juce::Point<float> cursor;
    float viewStart=0,viewSpan=1;juce::TextButton zoomIn{"+"},zoomOut{"-"},fitView{"FIT"};
    mutable infinity::EnvelopeTimeline timeline;
    mutable juce::String timelinePreset;
    bool useEnvelopeTime()const{return !gate&&get(p.lfoParameterId(lfo,"Mode"))>1.5f;}
    double displaySeconds()const{
        const double cycle=spanSeconds();
        if(!useEnvelopeTime()){timeline.reset();return cycle;}
        const auto preset=p.selectedPresetKey();
        if(timelinePreset!=preset){timelinePreset=preset;timeline.reset();}
        return timeline.span(cycle,.25);
    }
    float axisAt(float pixel)const{
        const auto r=graph();
        return viewStart+(pixel-r.getX())/juce::jmax(1.f,r.getWidth())*viewSpan;
    }
    float timeAt(float pixel)const{
        return juce::jlimit(0.f,1.f,axisAt(pixel)*float(displaySeconds()/spanSeconds()));
    }
    float pixelAt(float time)const{
        const auto r=graph();
        return r.getX()+(time*float(spanSeconds()/displaySeconds())-viewStart)/viewSpan*r.getWidth();
    }
    bool beyondEnvelope(float pixel)const{return useEnvelopeTime()&&pixel>pixelAt(1.f)+5.f;}

    std::vector<studio::EditableCurve> undoCurves,redoCurves;
    juce::String historyPreset;
    void syncHistory(){const auto key=p.selectedPresetKey();if(historyPreset!=key){undoCurves.clear();redoCurves.clear();historyPreset=key;}}
    inline static studio::EditableCurve copiedCurve;
    inline static bool hasCopiedCurve=false;
    void checkpoint(){syncHistory();undoCurves.push_back(curve());if(undoCurves.size()>32)undoCurves.erase(undoCurves.begin());redoCurves.clear();}
    void apply(const studio::EditableCurve& c){finish();ensureCurve();float range=1;if(!gate){for(int i=0;i<c.count;++i)range=juce::jmax(range,std::abs(c.bend[size_t(i)]));range=juce::jlimit(1.f,3.f,range);set("lfoBendRange"+juce::String(lfo),range);}set(field("Count"),float(c.count));for(int i=0;i<c.count;++i){set(pointId("X",i),c.x[size_t(i)]);set(yId(i),c.y[size_t(i)]);set(pointId("Bend",i),c.bend[size_t(i)]/range);}changed();}
    void edit(int action){
        syncHistory();
        if(action==1){copiedCurve=curve();hasCopiedCurve=true;return;}
        if(action==3){if(undoCurves.empty())return;redoCurves.push_back(curve());auto c=undoCurves.back();undoCurves.pop_back();apply(c);return;}
        if(action==4){if(redoCurves.empty())return;undoCurves.push_back(curve());auto c=redoCurves.back();redoCurves.pop_back();apply(c);return;}
        if(action==2&&!hasCopiedCurve)return;
        auto c=action==2?copiedCurve:curve();checkpoint();
        if(action==5)for(int i=0;i<c.count;++i)c.y[size_t(i)]=1-c.y[size_t(i)];
        if(action==6){auto old=c;for(int i=0;i<c.count;++i){const int j=c.count-1-i;c.x[size_t(i)]=1-old.x[size_t(j)];c.y[size_t(i)]=old.y[size_t(j)];c.bend[size_t(i)]=i<c.count-1?-old.bend[size_t(j-1)]:0;}}
        if(action==7||action==8)for(int i=0;i<c.count;++i)c.y[size_t(i)]=juce::jlimit(0.f,1.f,.5f+(c.y[size_t(i)]-.5f)*(action==7?.5f:2.f));
        if(action==9)for(int i=0;i<c.count;++i)c.bend[size_t(i)]=0;
        if(action==10){float lo=1,hi=0;for(int i=0;i<c.count;++i){lo=std::min(lo,c.y[size_t(i)]);hi=std::max(hi,c.y[size_t(i)]);}if(hi-lo>.00001f)for(int i=0;i<c.count;++i)c.y[size_t(i)]=(c.y[size_t(i)]-lo)/(hi-lo);}
        if(action==11)for(int i=1;i<c.count-1;++i)c.x[size_t(i)]=float(i)/(c.count-1);
        if(action==12||action==13||action==14){c.count=2;c.x[0]=0;c.x[1]=1;c.y[0]=c.y[1]=action==12?0.f:action==13?.5f:1.f;c.bend[0]=c.bend[1]=0;}
        apply(c);
    }
    void menuAt(const juce::MouseEvent& e){
        juce::PopupMenu menu;menu.addItem(1,"Copy shape");menu.addItem(2,"Paste shape",hasCopiedCurve);menu.addSeparator();menu.addItem(3,"Undo curve edit",!undoCurves.empty());menu.addItem(4,"Redo curve edit",!redoCurves.empty());menu.addSeparator();
        menu.addItem(5,"Invert vertically");menu.addItem(6,"Reverse in time");menu.addItem(7,"Half depth around centre");menu.addItem(8,"Double depth around centre");menu.addItem(9,"Straighten all segments");menu.addItem(10,"Fit shape to full depth");menu.addItem(11,"Space points evenly");menu.addSeparator();menu.addItem(12,"Flat at 0%");menu.addItem(13,"Flat at 50%");menu.addItem(14,"Flat at 100%");
        const float x=juce::jlimit(0.0f,.999f,timeAt(e.position.x));
        if(!gate){menu.addSeparator();menu.addItem(20,"Set envelope loopback here");menu.addItem(21,"Clear envelope loopback");}
        juce::Component::SafePointer<CurveEditor> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe,x](int action){if(!safe||action==0)return;if(action>=20)safe->set(safe->p.lfoParameterId(safe->lfo,"Loopback"),action==20?x:-1);else safe->edit(action);});
    }
    double spanSeconds()const{if(gate){if(get("gateSync")<.5f)return 1.0/juce::jmax(.01f,get("gateHz"));const int rate=int(get("gateMode"))==0?int(get("gateRate"))+4:int(get("gateCurveRate"));return 60.0/p.hostBpm()*std::exp2(juce::jlimit(0,10,rate)-4);}const auto value=[this](const char* field){return get(p.lfoParameterId(lfo,field));};return timingui::cycleSeconds(value("Sync")>.5f,value("Speed"),int(value("Bars")),p.hostBpm(),value("Triplet")>.5f,value("Dotted")>.5f,0);}
    void track(juce::Point<float> pos){cursor=pos;showPosition=true;setTooltip(positionText()+". Drag a point to move it, or drag the line to bend it.");repaint();}
    juce::StringArray gestures;
    float get(const juce::String& id)const{return p.state.getRawParameterValue(id)->load();}
    void write(const juce::String& id,float v){auto* a=p.state.getParameter(id);a->setValueNotifyingHost(a->convertTo0to1(v));}
    void set(const juce::String& id,float v){auto* a=p.state.getParameter(id);a->beginChangeGesture();write(id,v);a->endChangeGesture();}
    juce::String field(const char* suffix)const{return gate?"gateCurve"+juce::String(suffix):p.lfoParameterId(lfo,(juce::String("Curve")+suffix).toRawUTF8());}
    juce::String pointId(const char* suffix,int i)const{return gate?"gateCurve"+juce::String(suffix)+juce::String(i):p.lfoParameterId(lfo,suffix)+juce::String(i);}
    int count()const{return gate?juce::jlimit(2,33,int(get(field("Count")))):p.lfoCurve(lfo).count;}
    juce::String yId(int i)const{return pointId("Y",i);}
    float xAt(int i)const{return gate?get(pointId("X",i)):p.lfoCurve(lfo).x[size_t(i)];}
    juce::Rectangle<float> graph()const{return graphui::plot(getLocalBounds());}
    juce::Point<float> point(int i)const{auto r=graph();return {pixelAt(xAt(i)),r.getBottom()-(gate?get(yId(i)):p.lfoCurve(lfo).y[size_t(i)])*r.getHeight()};}
    int nearest(juce::Point<float> pos)const{int best=-1;float distance=10;for(int i=0;i<count();++i){const float d=pos.getDistanceFrom(point(i));if(d<distance){distance=d;best=i;}}return best;}
    studio::EditableCurve curve()const{if(!gate)return p.lfoCurve(lfo);studio::EditableCurve c;if(get("gateMode")<.5f){c.count=0;float previous=get("gateStep0");const auto add=[&](float x,float y){const auto n=size_t(c.count++);c.x[n]=x;c.y[n]=y;c.bend[n]=0;};add(0,previous);for(int i=1;i<16;++i){const float next=get("gateStep"+juce::String(i));if(std::abs(next-previous)>.000001f){add(float(i)/16-.00001f,previous);add(float(i)/16,next);}previous=next;}add(1,previous);return c;}c.count=count();for(int i=0;i<c.count;++i){c.x[size_t(i)]=xAt(i);c.y[size_t(i)]=get(yId(i));c.bend[size_t(i)]=get(pointId("Bend",i));}return c;}
    void begin(const juce::String& id){if(!gestures.contains(id)){p.state.getParameter(id)->beginChangeGesture();gestures.add(id);}}
    void finish(){for(const auto& id:gestures)p.state.getParameter(id)->endChangeGesture();gestures.clear();drag=segment=-1;painting=false;}
    void ensureCurve(){if(gate){if(get("gateMode")<.5f)p.useGateCurveFromSteps();}else p.enableLfoCurve(lfo);}
    void changed(){if(edited)edited();repaint();}
public:
    juce::Rectangle<float> plotBounds()const{return graph();}
    float visibleTimeSpan()const{return viewSpan;}
    float curveTimeAt(float pixel)const{return timeAt(pixel);}
    void timeZoom(float span,float anchor=0){finish();const float old=viewSpan;viewSpan=juce::jlimit(1.f/64,1.f,span);viewStart=juce::jlimit(0.f,1-viewSpan,anchor==0?viewStart:anchor-(anchor-viewStart)*viewSpan/old);if(viewSpan==1)viewStart=0;zoomOut.setEnabled(viewSpan<1);fitView.setEnabled(viewSpan<1||!gate);zoomIn.setEnabled(viewSpan>1.f/64);fitView.setButtonText("FIT");repaint();}
    void resized()override{const int x=juce::jmax(32,getWidth()-89);zoomOut.setBounds(x,0,22,16);fitView.setBounds(x+23,0,35,16);zoomIn.setBounds(x+59,0,22,16);}
    juce::String positionText()const{const auto r=graph();const auto seconds=displaySeconds()*juce::jlimit(0.f,1.f,axisAt(cursor.x));const float y=1-juce::jlimit(0.0f,1.0f,(cursor.y-r.getY())/juce::jmax(1.0f,r.getHeight()));if(segment>=0)return "Curve "+graphui::number(curve().bend[size_t(segment)]*100)+"%";return graphui::time(seconds)+" / "+graphui::number(y*100)+"%";}
    void mouseMove(const juce::MouseEvent& e)override{track(e.position);}
    void mouseExit(const juce::MouseEvent&)override{showPosition=false;repaint();}
    std::function<void()> edited;
    CurveEditor(SpaceInfinityProcessor& processor,bool isGate):p(processor),gate(isGate){setName(gate?"Audio gate curve":"LFO 1 curve");setMouseCursor(juce::MouseCursor::CrosshairCursor);setWantsKeyboardFocus(true);setTooltip("Drag points to move them. Drag the line to bend it. Use + to zoom in on a short attack.");for(auto* b:{&zoomIn,&zoomOut,&fitView})addAndMakeVisible(*b);zoomIn.setName("LFO curve zoom in");zoomOut.setName("LFO curve zoom out");fitView.setName("LFO curve fit view");zoomIn.setTooltip("Spread out the start of the shape, up to 64x. This does not change its length or sound.");zoomOut.setTooltip("Show twice as much of the shape.");fitView.setTooltip("Refit the time axis to the current envelope.");zoomIn.onClick=[this]{timeZoom(viewSpan*.5f);};zoomOut.onClick=[this]{timeZoom(viewSpan*2);};fitView.onClick=[this]{timeline.reset();timeZoom(1);};timeZoom(1);}
    ~CurveEditor()override{finish();}
    void selectLfo(int i){finish();if(lfo!=i){undoCurves.clear();redoCurves.clear();timeline.reset();timeZoom(1);}lfo=i;setName("LFO "+juce::String(i+1)+" curve");repaint();}
    bool keyPressed(const juce::KeyPress& key)override{if(!key.getModifiers().isCommandDown())return false;const auto code=key.getKeyCode();if(code=='C'){edit(1);return true;}if(code=='V'){edit(2);return true;}if(code=='Z'){edit(key.getModifiers().isShiftDown()?4:3);return true;}if(code=='Y'){edit(4);return true;}return false;}
    void setSnap(int n){snap=juce::jlimit(2,64,n);repaint();}
    void setSnapEnabled(bool enabled){snapEnabled=enabled;}
    void setPaintMode(bool enabled){paintMode=enabled;}
    void paint(juce::Graphics& g)override{
        const auto r=graph();g.fillAll(juce::Colour(0xff0e0f10));HardwareTheme::display(g,r);
        g.setColour(juce::Colour(0xff303338));for(int i=1;i<snap;++i){const float x=pixelAt(float(i)/snap);if(x>=r.getX()&&x<=r.getRight())g.drawVerticalLine(juce::roundToInt(x),r.getY(),r.getBottom());}
        for(int i=1;i<4;++i)g.drawHorizontalLine(juce::roundToInt(r.getY()+r.getHeight()*i/4),r.getX(),r.getRight());
        const bool legacy=gate&&get("gateMode")<.5f;
        juce::Path path;const auto c=curve();
        const double seconds=displaySeconds();
        const float extent=float(seconds/spanSeconds());
        for(int i=0;i<=512;++i){const float fraction=float(i)/512,x=juce::jlimit(0.f,1.f,(viewStart+fraction*viewSpan)*extent);const float y=legacy?get("gateStep"+juce::String(juce::jmin(15,int(x*16)))):c.value(x);const float px=r.getX()+fraction*r.getWidth(),py=r.getBottom()-y*r.getHeight();if(i==0)path.startNewSubPath(px,py);else path.lineTo(px,py);}
        auto fill=path;fill.lineTo(r.getBottomRight());fill.lineTo(r.getBottomLeft());fill.closeSubPath();
        g.setGradientFill(juce::ColourGradient(HardwareTheme::activeLight().withAlpha(.24f),0,r.getY(),HardwareTheme::activeLight().withAlpha(.015f),0,r.getBottom(),false));g.fillPath(fill);
        HardwareTheme::signalTrace(g,path,r);
        if(!legacy)for(int i=0;i<count();++i){const auto pt=point(i);if(!r.expanded(1).contains(pt))continue;g.setColour(juce::Colour(0xff0f1112));g.fillEllipse(pt.x-4,pt.y-4,8,8);g.setColour(juce::Colour(i==drag?0xffffffff:0xffceeeff));g.fillEllipse(pt.x-2.6f,pt.y-2.6f,5.2f,5.2f);}
        if(!legacy)for(int i=0;i<c.count-1;++i){const float x=(c.x[size_t(i)]+c.x[size_t(i+1)])*.5f;const auto pt=juce::Point<float>(pixelAt(x),r.getBottom()-c.value(x)*r.getHeight());if(!r.contains(pt))continue;g.setColour(juce::Colour(0xff76ceff));g.drawEllipse(pt.x-3,pt.y-3,6,6,1);}
        const float phase=gate?p.gatePhaseView():p.lfoDisplayPhase(lfo);g.setColour(juce::Colour(0x7776ceff));const float phasePixel=pixelAt(phase);if(phasePixel>=r.getX()&&phasePixel<=r.getRight())g.drawVerticalLine(juce::roundToInt(phasePixel),r.getY(),r.getBottom());
        graphui::levels(g,r);graphui::times(g,r,seconds*viewSpan,seconds*viewStart);if(showPosition)graphui::badge(g,r,positionText());
        if(legacy){g.setFont(instrument::body(10));g.setColour(juce::Colour(0xffdbd6df));g.drawText("STEP PATTERN / edit to convert to a curve",r.toNearestInt().reduced(8).withHeight(18),juce::Justification::centredLeft);}
    }
    void mouseDown(const juce::MouseEvent& e)override{
        if(!gate&&e.mods.isCtrlDown()){finish();return;}
        if(e.mods.isPopupMenu()){finish();menuAt(e);return;}
        finish();if(!graph().expanded(4).contains(e.position)||beyondEnvelope(e.position.x))return;checkpoint();ensureCurve();painting=paintMode||e.mods.isShiftDown();
        if(painting){const auto c=curve();set(field("Count"),17);for(int i=0;i<17;++i){set(pointId("X",i),float(i)/16);set(yId(i),c.value(float(i)/16));set(pointId("Bend",i),0);}}
        if(painting){drag=juce::jlimit(0,16,juce::roundToInt(timeAt(e.position.x)*16));for(int i=0;i<17;++i)begin(yId(i));}
        else{drag=nearest(e.position);if(drag>=0){begin(yId(drag));if(drag>0&&drag<count()-1)begin(pointId("X",drag));}
            else{const float x=timeAt(e.position.x);segment=0;while(segment<count()-2&&xAt(segment+1)<x)++segment;const auto id=pointId("Bend",segment);startBend=curve().bend[size_t(segment)];begin(id);}}
        mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent& e)override{
        if(!gate&&e.mods.isCtrlDown()){if(e.getDistanceFromDragStart()>5)if(auto* container=juce::DragAndDropContainer::findParentDragContainerFor(this))if(!container->isDragAndDropActive())container->startDragging("INFINITY:LFO:"+juce::String(lfo),this);return;}
        track(e.position);const auto r=graph();float x=timeAt(e.position.x),y=1-juce::jlimit(0.0f,1.0f,(e.position.y-r.getY())/r.getHeight());
        if(snapEnabled||e.mods.isAltDown()){x=std::round(x*snap)/snap;y=std::round(y*snap)/snap;}
        if(segment>=0){const float effective=juce::jlimit(gate?-1.f:-3.f,gate?1.f:3.f,startBend-float(e.getDistanceFromDragStartY())/r.getHeight()*(e.mods.isShiftDown()?.2f:2.f));float range=1;if(!gate){const auto rangeId="lfoBendRange"+juce::String(lfo);range=get(rangeId);const float next=juce::jmax(range,std::abs(effective));if(next>range){for(int i=0;i<count();++i)if(i!=segment)set(pointId("Bend",i),get(pointId("Bend",i))*range/next);set(rangeId,next);range=next;}}write(pointId("Bend",segment),effective/range);}
        else if(drag>=0&&painting){const int next=juce::jlimit(0,16,juce::roundToInt(x*16)),first=drag;const float old=get(yId(first));for(int i=std::min(first,next);i<=std::max(first,next);++i){const float t=first==next?1:float(i-first)/float(next-first);write(yId(i),old+(y-old)*t);}drag=next;}
        else if(drag>=0){if(drag>0&&drag<count()-1)write(pointId("X",drag),juce::jlimit(xAt(drag-1)+.000001f,xAt(drag+1)-.000001f,x));write(yId(drag),y);}
        if(drag>=0&&!painting)cursor=point(drag);setTooltip(positionText());changed();
    }
    void mouseUp(const juce::MouseEvent&)override{finish();}
    void mouseDoubleClick(const juce::MouseEvent& e)override{
        finish();if(!graph().expanded(4).contains(e.position)||beyondEnvelope(e.position.x))return;checkpoint();ensureCurve();
        const int old=count(),hit=nearest(e.position);
        if(hit>0&&hit<old-1){for(int i=hit;i<old-1;++i){set(pointId("X",i),xAt(i+1));set(yId(i),get(yId(i+1)));set(pointId("Bend",i),get(pointId("Bend",i+1)));}set(field("Count"),float(old-1));}
        else if(hit<0&&old<33){const auto r=graph();float x=juce::jlimit(.00001f,.99999f,timeAt(e.position.x));if(snapEnabled||e.mods.isAltDown())x=juce::jlimit(.00001f,.99999f,std::round(x*snap)/snap);int at=1;while(at<old-1&&xAt(at)<x)++at;for(int i=old;i>at;--i){set(pointId("X",i),xAt(i-1));set(yId(i),get(yId(i-1)));set(pointId("Bend",i),get(pointId("Bend",i-1)));}set(pointId("X",at),x);set(yId(at),1-juce::jlimit(0.0f,1.0f,(e.position.y-r.getY())/r.getHeight()));set(pointId("Bend",at),0);set(field("Count"),float(old+1));}
        changed();
    }
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)override{if(e.mods.isCtrlDown()){timeZoom(viewSpan*(wheel.deltaY>0?.5f:2.f),axisAt(e.position.x));return;}if(e.mods.isShiftDown()&&!e.mods.isAltDown()&&viewSpan<1){viewStart=juce::jlimit(0.f,1-viewSpan,viewStart-wheel.deltaY*viewSpan);repaint();return;}if(!e.mods.isAltDown()){juce::Component::mouseWheelMove(e,wheel);return;}checkpoint();ensureCurve();const float x=timeAt(e.position.x);int at=0;while(at<count()-2&&xAt(at+1)<x)++at;const auto id=pointId("Bend",at);set(id,juce::jlimit(-1.0f,1.0f,get(id)+wheel.deltaY*(e.mods.isShiftDown()?.05f:.5f)));changed();}
    void shape(int index){finish();checkpoint();ensureCurve();if(gate)set("gateMode",1);else set("lfoBendRange"+juce::String(lfo),1);
        const auto preset=curveui::shape(index);set(field("Count"),float(preset.count));
        for(int i=0;i<preset.count;++i){const auto n=size_t(i);set(pointId("X",i),preset.x[n]);set(pointId("Bend",i),preset.bend[n]);set(yId(i),preset.y[n]);}
        changed();}


};
class LfoPane:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;std::function<void(std::unique_ptr<juce::Component>,juce::Component&,juce::Rectangle<int>)> open;
    int selected=0;ModSourceButton source;juce::ComboBox selector,shape,sync,rate,mode,grid;juce::ToggleButton enabled{"ON"},snap{"Snap"},draw{"Draw"};ModSlider speed;juce::Label timing;juce::TextButton routes{"ROUTES"},expand{"ADVANCED"},timingMore{"TIMING"};CurveEditor graph;LfoPluckShaper pluck;bool timingExtras=false;
    std::array<ModSlider,4> advanced;std::array<juce::Label,4> advancedLabels;juce::ComboBox direction;std::array<juce::ToggleButton,4> advancedButtons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> advancedBindings;std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> advancedButtonBindings;std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> directionBind;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> syncBind,rateBind,modeBind;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> speedBind;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledBind;
    void updateTiming(){
        const auto get=[this](const char* field){return p.state.getRawParameterValue(p.lfoParameterId(selected,field))->load();};const bool synced=get("Sync")>.5f;const int division=int(get("Bars"));const double bpm=p.hostBpm();
        const double seconds=timingui::cycleSeconds(synced,get("Speed"),division,bpm,get("Triplet")>.5f,get("Dotted")>.5f,int(get("Direction")));
        const juce::StringArray names{"1 bar","2 bars","4 bars","8 bars","1/2 bar","1/4 bar","1/8 bar","1/16 bar"};
        auto text=synced?names[juce::jlimit(0,7,division)]:juce::String(get("Speed"),2)+" Hz";
        if(synced&&get("Triplet")>.5f)text+=" T";if(synced&&get("Dotted")>.5f)text+=" D";if(get("Direction")==2)text+=" PP";
        text+="  |  "+timingui::duration(seconds);timing.setText(text,juce::dontSendNotification);timing.setName("LFO "+juce::String(selected+1)+" cycle time");timing.setTooltip("Base "+juce::String(get("Mode")==2?"pass":"cycle")+": "+timingui::duration(seconds)+" at "+juce::String(bpm,2)+" BPM. Bars contain four quarter notes. Triplet, dotted and ping-pong direction are included. Rate modulation can vary the instantaneous duration.");
    }
    void updateShape(){
        shape.setName("LFO "+juce::String(selected+1)+" shape");
        shape.setTextWhenNothingSelected("Custom");
        float a=0,d=0;shape.setSelectedId(lfopluck::times(p,selected,a,d)?8:curveui::shapeIndex(p.lfoCurve(selected))+1,juce::dontSendNotification);
    }
    void timerCallback()override{if(isShowing()){updateTiming();updateShape();pluck.refresh();graph.repaint();}}
public:
    LfoPane(SpaceInfinityProcessor& processor,int initial,decltype(open) opener):p(processor),open(std::move(opener)),graph(p,false),pluck(p){
        const char* titles[]{"PHASE","DELAY","RISE","SMOOTH"};for(int i=0;i<4;++i){auto& knob=advanced[size_t(i)];knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,72,18);knob.setMouseDragSensitivity(300);advancedLabels[size_t(i)].setText(titles[i],juce::dontSendNotification);advancedLabels[size_t(i)].setJustificationType(juce::Justification::centred);addAndMakeVisible(knob);addAndMakeVisible(advancedLabels[size_t(i)]);}
        direction.addItemList({"Forward","Reverse","Ping Pong"},1);addAndMakeVisible(direction);const char* switches[]{"MONO","TRIP","DOT","HOST"};for(int i=0;i<4;++i){advancedButtons[size_t(i)].setButtonText(switches[i]);addAndMakeVisible(advancedButtons[size_t(i)]);}
        selector.addItemList({"LFO 1","LFO 2","LFO 3"},1);selector.onChange=[this]{select(selector.getSelectedId()-1);};
        source.onClick=[this]{juce::PopupMenu menu;for(int n=0;n<3;++n)menu.addItem(n+1,"LFO "+juce::String(n+1));const juce::Component::SafePointer<LfoPane> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&source),[safe](int id){if(safe&&id>0)safe->select(id-1);});};
        source.setTooltip("Drag this LFO onto a synth or FX control. Edit its signed amount at the destination.");
        shape.addItemList({"Sine","Triangle","Ramp up","Ramp down","Square","Sidechain","Random steps","Pluck"},1);shape.setTextWhenNothingSelected("Custom");shape.onChange=[this]{if(shape.getSelectedId()==8)pluck.use();else if(shape.getSelectedId())graph.shape(shape.getSelectedId()-1);};
        sync.addItemList({"Hz","BPM"},1);sync.onChange=[this]{resized();updateTiming();};rate.addItemList({"1 bar","2 bars","4 bars","8 bars","1/2 bar","1/4 bar","1/8 bar","1/16 bar"},1);mode.addItemList({"Free","Retrigger","Envelope"},1);
        grid.addItemList({"4","8","16","32"},1);grid.setSelectedId(3);grid.onChange=[this]{graph.setSnap(grid.getText().getIntValue());};snap.onClick=[this]{graph.setSnapEnabled(snap.getToggleState());};draw.onClick=[this]{graph.setPaintMode(draw.getToggleState());};
        speed.setSliderStyle(juce::Slider::LinearHorizontal);speed.setTextBoxStyle(juce::Slider::TextBoxRight,false,67,20);speed.setMouseDragSensitivity(350);speed.setPopupDisplayEnabled(true,true,this);
        speed.textFromValueFunction=[](double v){return juce::String(v,3)+" Hz";};speed.valueFromTextFunction=timingui::frequencyFromText;speed.setTooltip("Free-running rate. Type Hz or a cycle duration such as 500 ms or 2 s. Shift-drag for fine adjustment.");
        timing.setFont(instrument::body(10));timing.setColour(juce::Label::textColourId,juce::Colour(0xff80b5d3));timing.setJustificationType(juce::Justification::centred);addAndMakeVisible(timing);
        for(juce::Component* c:std::array<juce::Component*,15>{&source,&selector,&shape,&sync,&rate,&mode,&grid,&enabled,&snap,&draw,&speed,&routes,&expand,&graph,&hint})addAndMakeVisible(c);
        hint.setText("Drag points to move / drag between points to bend",juce::dontSendNotification);hint.setFont(instrument::body(9));hint.setJustificationType(juce::Justification::centredLeft);
        graph.edited=[this]{updateShape();};routes.onClick=[this]{open(std::make_unique<RoutePanel>(p,selected+3,true),*this,getLocalBounds());};
        addAndMakeVisible(pluck);addAndMakeVisible(timingMore);timingMore.onClick=[this]{timingExtras=!timingExtras;timingMore.setButtonText(timingExtras?"HIDE TIMING":"TIMING");resized();};pluck.changed=[this]{graph.repaint();resized();updateTiming();updateShape();};
        expand.onClick=[this]{auto pane=std::make_unique<LfoPane>(p,selected,open);pane->setSize(760,500);pane->expand.setVisible(false);open(std::move(pane),*this,getLocalBounds());};select(initial);startTimerHz(20);
    }
    ~LfoPane()override{stopTimer();}
    juce::Label hint;
    int referenceGraphHeight=0;
    void matchGraphHeight(int height){if(referenceGraphHeight==height)return;referenceGraphHeight=height;resized();}
    void select(int i){selected=juce::jlimit(0,2,i);pluck.select(selected);setName("LFO "+juce::String(selected+1)+" editor");selector.setSelectedId(selected+1,juce::dontSendNotification);source.setButtonText("LFO "+juce::String(selected+1)+" +");source.description="INFINITY:LFO:"+juce::String(selected);source.setTooltip("Drag directly onto a compatible control, including SUB LEVEL. Ctrl-drag the graph also assigns this LFO. Adjust amount on the destination.");graph.selectLfo(selected);
        advancedBindings.clear();advancedButtonBindings.clear();directionBind.reset();const char* fields[]{"Phase","Delay","Rise","Smooth"};const char* toggles[]{"Mono","Triplet","Dotted","Host"};for(int n=0;n<4;++n){auto& knob=advanced[size_t(n)];const auto id=p.lfoParameterId(selected,fields[n]);knob.initialiseModulation(p,id);knob.setName("LFO "+juce::String(selected+1)+" "+fields[n]);advancedBindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,knob));advancedButtonBindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,p.lfoParameterId(selected,toggles[n]),advancedButtons[size_t(n)]));knob.textFromValueFunction=[n](double v){return n==0?juce::String(v*360,1)+" deg":n==3?juce::String(v,1)+" ms":timingui::duration(v);};knob.valueFromTextFunction=[n](const juce::String& text){return n==0?text.getDoubleValue()/360:n==3?text.getDoubleValue()*(text.containsIgnoreCase("ms")?1:text.trim().endsWithIgnoreCase("s")?1000:1):timingui::secondsFromText(text);};knob.updateText();}directionBind=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,p.lfoParameterId(selected,"Direction"),direction);
        syncBind.reset();rateBind.reset();modeBind.reset();speedBind.reset();enabledBind.reset();
        syncBind=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,p.lfoParameterId(selected,"Sync"),sync);rateBind=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,p.lfoParameterId(selected,"Bars"),rate);modeBind=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,p.lfoParameterId(selected,"Mode"),mode);speedBind=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,p.lfoParameterId(selected,"Speed"),speed);enabledBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,p.lfoParameterId(selected,"Enabled"),enabled);speed.initialiseModulation(p,p.lfoParameterId(selected,"Speed"));speed.setName("LFO "+juce::String(selected+1)+" rate");speed.textFromValueFunction=[](double v){return juce::String(v,3)+" Hz";};speed.valueFromTextFunction=timingui::frequencyFromText;speed.updateText();resized();updateTiming();updateShape();repaint();
    }
    void resized()override{auto r=getLocalBounds().reduced(6);auto top=r.removeFromTop(23);enabled.setBounds(top.removeFromRight(49));const bool compact=getWidth()<220;selector.setVisible(!compact);source.setBounds(compact?top:top.removeFromLeft(76));if(!compact)selector.setBounds(top);
        top=r.removeFromTop(24);shape.setBounds(top.removeFromLeft(top.getWidth()/2).reduced(1));mode.setBounds(top.reduced(1));
        auto foot=r.removeFromBottom(23);sync.setBounds(foot.removeFromLeft(57));rate.setBounds(foot);speed.setBounds(foot);rate.setVisible(sync.getSelectedId()==2);speed.setVisible(sync.getSelectedId()==1);
        timing.setBounds(r.removeFromBottom(19).reduced(1,0));
        const bool full=getHeight()>320;grid.setVisible(full);snap.setVisible(full);draw.setVisible(full);
        auto tools=r.removeFromBottom(23);if(full){const int w=tools.getWidth()/5;grid.setBounds(tools.removeFromLeft(w));snap.setBounds(tools.removeFromLeft(w));draw.setBounds(tools.removeFromLeft(w));routes.setBounds(tools.removeFromLeft(w));timingMore.setBounds(tools);}else{routes.setBounds(tools.removeFromLeft(tools.getWidth()/2).reduced(1));expand.setBounds(tools.reduced(1));}
        pluck.setVisible(full);timingMore.setVisible(full);expand.setVisible(!full);if(full)pluck.setBounds(r.removeFromBottom(83));const bool extra=full&&timingExtras;direction.setVisible(extra);for(auto& button:advancedButtons)button.setVisible(extra);for(int i=0;i<4;++i){advanced[size_t(i)].setVisible(extra);advancedLabels[size_t(i)].setVisible(extra);}
        if(extra){auto knobs=r.removeFromBottom(75);for(int i=0;i<4;++i){auto cell=knobs.removeFromLeft(knobs.getWidth()/(4-i));advancedLabels[size_t(i)].setBounds(cell.removeFromTop(17));advanced[size_t(i)].setBounds(cell);}auto switches=r.removeFromBottom(24);direction.setBounds(switches.removeFromLeft(switches.getWidth()/3));for(int i=0;i<4;++i)advancedButtons[size_t(i)].setBounds(switches.removeFromLeft(switches.getWidth()/(4-i)));}
        hint.setVisible(full);if(full)hint.setBounds(r.removeFromBottom(15));int graphHeight=juce::jmin(r.getHeight(),juce::jmax(32,juce::roundToInt(r.getWidth()/1.5f)));if(!full&&referenceGraphHeight>0)graphHeight=juce::jmin(graphHeight,referenceGraphHeight);graph.setBounds(r.withSizeKeepingCentre(r.getWidth(),graphHeight));

    }
    void paint(juce::Graphics& g)override{HardwareTheme::module(g,getLocalBounds().toFloat(),true);if(!timing.getBounds().isEmpty()){g.setColour(juce::Colour(0xff0e0f10));g.fillRoundedRectangle(timing.getBounds().toFloat(),2);}}
};
class EnvelopePane:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;bool amp;bool amountDocked=false;std::function<void(std::unique_ptr<juce::Component>,juce::Component&,juce::Rectangle<int>)> open;EnvelopeView graph;juce::Point<int> referenceGraphSize;ModSourceButton source;juce::Label title;juce::TextButton contours{"CURVES"};juce::ToggleButton longEnv{"LONG x3"},declick{"DE-CLICK"},levelMatch{"LEVEL MATCH"},padRange{"PAD x12"};
    float lastTimeScale=0;
    std::array<ModSlider,6> knobs;std::array<juce::Label,6> labels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> bindings;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> longBind,declickBind,levelBind,padRangeBind;
    void timerCallback()override{
        const float scale=p.envelopeTimeScale(amp);
        if(lastTimeScale!=scale){
            lastTimeScale=scale;
            for(int i:{0,4}){
                knobs[size_t(i)].getProperties().set("timeDisplayScale",double(scale));
                knobs[size_t(i)].updateText();
                knobs[size_t(i)].repaint();
            }
        }
        graph.repaint();
    }
    void showContours(){auto panel=std::make_unique<EnvelopeContourPanel>(p);for(auto* parent=getParentComponent();parent;parent=parent->getParentComponent())if(auto* host=dynamic_cast<PopupHost*>(parent)){host->dismissPopupsFor(this);if(auto* editor=dynamic_cast<juce::AudioProcessorEditor*>(parent)){if(open){open(std::move(panel),*this,contours.getBounds());return;}juce::CallOutBox::launchAsynchronously(std::move(panel),editor->getLocalArea(this,contours.getBounds()),editor);return;}}}
public:
    juce::Point<int> graphSize()const{return {graph.getWidth(),graph.getHeight()};}
    void matchGraphSize(juce::Point<int> size){if(referenceGraphSize==size)return;referenceGraphSize=size;resized();}
    // Keep a single parameter attachment while placing depth with the filter.
    void dockAmount(juce::Component& host){if(amp)return;amountDocked=true;host.addAndMakeVisible(labels[5]);host.addAndMakeVisible(knobs[5]);labels[5].setText("ENV DEPTH",juce::dontSendNotification);resized();}
    void placeAmount(juce::Rectangle<int> cell){if(!amountDocked)return;labels[5].setBounds(cell.removeFromTop(10));knobs[5].setTextBoxStyle(juce::Slider::TextBoxBelow,false,64,13);knobs[5].setBounds(cell);}
    void visibilityChanged()override{if(amountDocked){labels[5].setVisible(isVisible());knobs[5].setVisible(isVisible());}}
    EnvelopePane(SpaceInfinityProcessor& processor,bool amplitude,std::function<void(std::unique_ptr<juce::Component>,juce::Component&,juce::Rectangle<int>)> opener={}):p(processor),amp(amplitude),open(std::move(opener)),graph(p,amp){
        setName(amp?"Amp envelope editor":"Filter envelope editor");graph.setPanelStyle(true);addAndMakeVisible(graph);
        if(amp){source.setButtonText("AMP ENV +");source.setName("Amp envelope modulation source");source.description="INFINITY:ENV:0";source.setTooltip("Drag AMP ENV onto a synth or FX knob; adjust its destination ring to set amount.");addAndMakeVisible(source);}else{title.setText("FILTER ENV",juce::dontSendNotification);title.setFont(instrument::heading(10));title.setColour(juce::Label::textColourId,HardwareTheme::activeLight());addAndMakeVisible(title);}
        const char* ampIds[]{"attack","ampHold","ampDecay","ampSustain","release"};const char* filterIds[]{"filterAttack","filterHold","filterDecay","filterSustain","filterRelease","filterEnvAmount"};const char* captions[]{"ATTACK","HOLD","DECAY","SUSTAIN","RELEASE","AMOUNT"};
        for(int i=0;i<(amp?5:6);++i){auto& knob=knobs[size_t(i)];const juce::String id=amp?ampIds[i]:filterIds[i];knob.initialiseModulation(p,id);knob.setName(juce::String(amp?"Amp ":"Filter ")+captions[i]);knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,65,16);knob.setMouseDragSensitivity(350);auto* parameter=p.state.getParameter(id);knob.setDoubleClickReturnValue(true,parameter->convertFrom0to1(parameter->getDefaultValue()));bindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,knob));
            labels[size_t(i)].setText(captions[i],juce::dontSendNotification);labels[size_t(i)].setJustificationType(juce::Justification::centred);labels[size_t(i)].setFont(instrument::body(9));labels[size_t(i)].setColour(juce::Label::textColourId,juce::Colour(0xffaab8c3));addAndMakeVisible(labels[size_t(i)]);addAndMakeVisible(knob);
            if(i==0||i==1||i==2||i==4)configureTimeKnob(knob);
            if(i==0||i==4){knob.getProperties().set("mainAmpTime",true);knob.getProperties().set("timeDisplayScale",double(p.envelopeTimeScale(amp)));}
            if(amp)knob.onDragStart=[this]{p.state.getParameter("ampTimed")->setValueNotifyingHost(1);};
            if(i==3){knob.textFromValueFunction=[](double v){return juce::String(v*100,0)+"%";};knob.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/100;};}
            if(i==5){knob.textFromValueFunction=[](double v){return juce::String(v,2)+" oct";};knob.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue();};}
            if(i==0||i==4){
                knob.textFromValueFunction=[this,k=&knob](double raw){
                    const double v=raw*p.envelopeTimeScale(amp);
                    if(k->getWidth()<46)return v<1?juce::String(v*1000,v<.01?1:0)+"ms":juce::String(v,v<10?1:0)+"s";
                    return v<.1?juce::String(v*1000,2)+" ms":juce::String(v,3)+" s";
                };
                knob.valueFromTextFunction=[this](const juce::String& t){
                    return t.getDoubleValue()/(t.containsIgnoreCase("ms")?1000:1)/p.envelopeTimeScale(amp);
                };
            }
            if(!amp&&i==5){knob.textFromValueFunction=[k=&knob](double v){return juce::String(v,k->getWidth()<46?1:2)+(k->getWidth()<46?"":" oct");};knob.setTooltip("Filter envelope amount in octaves.");}knob.updateText();
        }
        contours.onClick=[this]{showContours();};addAndMakeVisible(contours);
        if(amp){addAndMakeVisible(longEnv);addAndMakeVisible(declick);addAndMakeVisible(padRange);padRange.setTooltip("Extend attack and release on both envelopes to 12 seconds.");padRangeBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"padEnvelopeRange",padRange);longBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"ampLong",longEnv);declickBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"declickEnabled",declick);longEnv.onStateChange=[this]{timerCallback();};padRange.onStateChange=[this]{timerCallback();};}
        else{addAndMakeVisible(levelMatch);levelBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"levelMatch",levelMatch);levelMatch.setTooltip(controlhelp::forParameter("levelMatch")+" Toggle off/on to relearn; delay and reverb tails are not followed.");}startTimerHz(24);
    }
    void resized()override{
        auto r=getLocalBounds().reduced(6);auto header=r.removeFromTop(22);const bool compact=!amp&&getHeight()<190;
        contours.setBounds(header.removeFromRight(compact?50:62));
        if(compact){levelMatch.setButtonText("MATCH");levelMatch.setBounds(header.removeFromRight(65));title.setBounds(header);}
        else{if(amp)source.setBounds(header.reduced(0,1));else title.setBounds(header);auto options=r.removeFromTop(24);if(amp){const int width=options.getWidth()/3;longEnv.setBounds(options.removeFromLeft(width));padRange.setBounds(options.removeFromLeft(width));declick.setBounds(options);}else{levelMatch.setButtonText("LEVEL MATCH");levelMatch.setBounds(options.removeFromRight(108));}}
        const int count=amp||amountDocked?5:6;const bool twoRows=getWidth()<(count==5?215:310);const int rows=twoRows?2:1,columns=twoRows?3:count;
        auto controls=r.removeFromBottom(rows*65);auto graphArea=r.reduced(0,2);
        if(!amp&&referenceGraphSize.x>0&&referenceGraphSize.y>0)graphArea=graphArea.withSizeKeepingCentre(juce::jmin(graphArea.getWidth(),referenceGraphSize.x),juce::jmin(graphArea.getHeight(),referenceGraphSize.y));graph.setBounds(graphArea);
        for(int i=0;i<count;++i){const int row=i/columns,col=i%columns,cells=twoRows&&row==1?count-columns:columns,width=controls.getWidth()/columns,offset=(controls.getWidth()-width*cells)/2;auto cell=juce::Rectangle<int>(controls.getX()+offset+col*width,controls.getY()+row*65,width,65);labels[size_t(i)].setFont(instrument::heading(width<45?9.f:10.f));labels[size_t(i)].setBounds(cell.removeFromTop(13));knobs[size_t(i)].setTextBoxStyle(juce::Slider::TextBoxBelow,false,juce::jmax(30,width-2),15);knobs[size_t(i)].setBounds(cell.reduced(1,0));knobs[size_t(i)].updateText();
                knobs[size_t(i)].repaint();}
    }
    void paint(juce::Graphics& g)override{HardwareTheme::module(g,getLocalBounds().toFloat());}
};
#include "MacroCutoffCue.h"
class MainWorkbench:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;std::function<void(std::unique_ptr<juce::Component>,juce::Component&,juce::Rectangle<int>)> open;
    bool allMacros=false;int toneWidth=800;juce::TextButton more{"MORE"};
    std::array<ModSlider,7> macro;std::array<ModSourceButton,7> macroLabels;std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> bindings;EnvelopePane amp;std::array<std::unique_ptr<LfoPane>,2> lfos;juce::Rectangle<int> macroArea;
    void timerCallback()override{
        for(int i=0;i<4;++i)macroLabels[size_t(i+3)].setButtonText(p.state.state.getProperty("macroLabel"+juce::String(i),"MACRO "+juce::String(i+1)).toString()+" +");
        for(int i=0;i<7;++i){auto& k=macro[size_t(i)];const auto active=mainCutoffMacroAssigned(p,i);
            if(bool(k.getProperties()["mainCutoffMacro"])!=active){k.getProperties().set("mainCutoffMacro",active);k.repaint();}}
    }
public:
    int panelHeight()const{return juce::jmax(180,getHeight()-116);}
    juce::Point<int> ampGraphSize()const{return amp.graphSize();}
    juce::Point<int> lfoPanelSize()const{return {lfos[0]->getWidth(),lfos[0]->getHeight()};}
    int performanceWidth()const{return 372;}
    void setToneWidth(int width){toneWidth=width;resized();}
    void selectSource(int i){lfos[size_t(i==1?1:0)]->select(juce::jlimit(0,2,i));}
    MainWorkbench(SpaceInfinityProcessor& processor,decltype(open) opener):p(processor),open(std::move(opener)),amp(p,true,open){setName("Main envelopes, performance macros and LFO editor");setInterceptsMouseClicks(false,true);addAndMakeVisible(amp);addAndMakeVisible(more);more.setName("Show additional performance macros");more.onClick=[this]{allMacros=!allMacros;more.setButtonText(allMacros?"LESS":"MORE");resized();};
        for(int i=0;i<7;++i){const auto id=i<3?"macro"+juce::String(i):"freeMacro"+juce::String(i-3);auto& k=macro[size_t(i)];k.initialiseModulation(p,id);k.getProperties().set("hardwarePrimary",true);k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,50,12);bindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,k));auto* a=p.state.getParameter(id);k.setDoubleClickReturnValue(true,a->convertFrom0to1(a->getDefaultValue()));macroLabels[size_t(i)].setButtonText(i<3?p.macroNames()[i]+" +":p.state.state.getProperty("macroLabel"+juce::String(i-3),"MACRO "+juce::String(i-2)).toString()+" +");macroLabels[size_t(i)].description=i<3?"INFINITY:PERFORMANCE:"+juce::String(i):"INFINITY:MACRO:"+juce::String(i-3);macroLabels[size_t(i)].onClick=[this,i]{open(std::make_unique<RoutePanel>(p,i<3?i+6:i==6?10:i-3,true),*this,getLocalBounds());};k.textFromValueFunction=[](double v){return juce::String(v*100,0)+"%";};k.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/100;};k.updateText();addAndMakeVisible(k);addAndMakeVisible(macroLabels[size_t(i)]);}
        for(int i=0;i<2;++i){lfos[size_t(i)]=std::make_unique<LfoPane>(p,i,open);addAndMakeVisible(*lfos[size_t(i)]);}startTimerHz(24);
    }
    void resized()override{
        auto area=juce::Rectangle<int>(0,0,toneWidth,panelHeight());const int width=(area.getWidth()-16)/3;
        amp.setBounds(area.removeFromLeft(width));area.removeFromLeft(8);
        lfos[0]->setBounds(area.removeFromLeft(width));area.removeFromLeft(8);lfos[1]->setBounds(area.withWidth(width));for(auto& lfo:lfos)lfo->matchGraphHeight(amp.graphSize().y);
        macroArea={0,getHeight()-108,performanceWidth(),108};
        const int order[]{3,4,5,6,0,1,2},count=allMacros?7:4;
        for(int i=0;i<7;++i){macro[size_t(i)].setVisible(false);macroLabels[size_t(i)].setVisible(false);}
        for(int n=0;n<count;++n){const int i=order[n],cellWidth=macroArea.getWidth()/count;
            auto cell=juce::Rectangle<int>(macroArea.getX()+n*cellWidth,macroArea.getY()+20,cellWidth,84);
            macroLabels[size_t(i)].setBounds(cell.removeFromTop(15).reduced(3,0));
            macro[size_t(i)].setBounds(cell.withSizeKeepingCentre(juce::jmin(76,cellWidth-6),69));
            macro[size_t(i)].setVisible(true);macroLabels[size_t(i)].setVisible(true);
        }
        more.setBounds(macroArea.getRight()-46,macroArea.getY()+2,40,14);
    }
    void paint(juce::Graphics& g)override{
        HardwareTheme::module(g,macroArea.toFloat());g.setColour(instrument::colour(instrument::text));g.setFont(instrument::heading(9));
        g.drawText("PRESET MACROS",macroArea.withTrimmedLeft(7).withHeight(16).withWidth(200),juce::Justification::centredLeft);
    }

};
class UnisonPanel:public juce::Component {
    SpaceInfinityProcessor& p;juce::ComboBox mode,stack;juce::ToggleButton updated{"Updated unison"},reset{"Retrigger phase"},soft{"Soft voicing"},ensemble{"Ensemble"};std::array<ModSlider,5> knobs;std::array<juce::Label,5> labels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> bindings;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeBind,stackBind;std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> updatedBind,resetBind,softBind,ensembleBind;
public:
    UnisonPanel(SpaceInfinityProcessor& processor,int oscillator):p(processor){setName("Oscillator "+juce::String(oscillator+1)+" unison settings");const auto prefix="osc"+juce::String(oscillator+1);mode.addItemList({"Linear","Super","Exp","Inv","Random"},1);stack.addItemList({"Off","12 (1x)","12 (2x)","12 (3x)","12+7 (1x)","12+7 (2x)","12+7 (3x)","Center -12","Center -24"},1);for(juce::Component* c:std::array<juce::Component*,4>{&mode,&stack,&updated,&reset})addAndMakeVisible(c);
        modeBind=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,prefix+"UnisonMode",mode);stackBind=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,prefix+"Stack",stack);updatedBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"manualUnison",updated);resetBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,prefix+"PhaseReset",reset);
        soft.setTooltip("Soften the outer unison voices of both oscillators and spread the inner taps wider.");
        ensemble.setTooltip("Stable centre and staggered unison phases across both oscillators.");
        addAndMakeVisible(ensemble);
        ensembleBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"ensembleUnison",ensemble);
        addAndMakeVisible(soft);
        softBind=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"softUnison",soft);
        const char* fields[]{"Range","Phase","Rand","WTSpread","WarpSpread"};const char* captions[]{"RANGE (cents)","PHASE","RANDOM","WT SPREAD","WARP SPREAD"};for(int i=0;i<5;++i){auto& knob=knobs[size_t(i)];knob.initialiseModulation(p,prefix+fields[i]);knob.setName(prefix+" "+fields[i]);knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,76,20);knob.setMouseDragSensitivity(350);labels[size_t(i)].setText(captions[i],juce::dontSendNotification);labels[size_t(i)].setJustificationType(juce::Justification::centred);addAndMakeVisible(knob);addAndMakeVisible(labels[size_t(i)]);bindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,prefix+fields[i],knob));knob.textFromValueFunction=[i](double v){return i==0?juce::String(v,1)+" ct":i==1?juce::String(v*360,1)+" deg":juce::String(v*100,1)+"%";};knob.valueFromTextFunction=[i](const juce::String& t){return t.getDoubleValue()/(i==0?1:i==1?360:100);};knob.updateText();knob.onDragStart=[this,i,prefix]{p.state.getParameter("manualUnison")->setValueNotifyingHost(1);if((i==1||i==2)&&!ensemble.getToggleState())p.state.getParameter(prefix+"PhaseReset")->setValueNotifyingHost(0);};}
        setSize(536,212);
    }
    void resized() override {
        auto area=getLocalBounds().reduced(10);
        auto header=area.removeFromTop(28);
        mode.setBounds(header.removeFromLeft(104));
        header.removeFromLeft(6);
        stack.setBounds(header.removeFromLeft(118));
        header.removeFromLeft(6);
        updated.setBounds(header.removeFromLeft(130));
        reset.setBounds(header);
        auto footer=area.removeFromBottom(34);
        ensemble.setBounds(footer.removeFromLeft(116));
        soft.setBounds(footer.removeFromLeft(116));
        area.removeFromTop(8);
        for(size_t i=0;i<knobs.size();++i){
            auto cell=area.removeFromLeft(area.getWidth()/int(knobs.size()-i)).reduced(2,0);
            labels[i].setBounds(cell.removeFromTop(22));
            knobs[i].setBounds(cell);
        }
    }
    void paint(juce::Graphics& g)override {
        g.setColour(juce::Colour(0xffdbd6df));g.setFont(instrument::body(11));
        auto note=getLocalBounds().reduced(10).removeFromBottom(34).withTrimmedLeft(236);
        g.drawFittedText("Ensemble keeps a pitched centre and spreads the outer voices.\nSoft voicing applies to the original unison engine.",
                         note,juce::Justification::centredLeft,2);
    }
};
// Keep the released three-colour parameter intact. The extra attack sounds
// have their own appended ID, so old host automation is not renormalised.
class NoiseSoundChoice:public juce::ComboBox,private juce::Timer {
    SpaceInfinityProcessor* p=nullptr;
    void timerCallback()override{if(!p)return;const int attack=int(p->state.getRawParameterValue("noiseAttackType")->load());const int selected=attack?attack+3:int(p->state.getRawParameterValue("noiseType")->load())+1;if(getSelectedId()!=selected)setSelectedId(selected,juce::dontSendNotification);}
public:
    void initialise(SpaceInfinityProcessor& processor){p=&processor;clear();addItemList({"White","Dark","Bright","Click","Wood knock","Hard tap","Stick","Rim"},1);setName("Noise sound");setTooltip("Choose a continuous noise or a short attack sound. Click and knock sounds can be tuned in Noise controls.");
        onChange=[this]{const int selected=getSelectedId();if(!p||selected<1)return;const auto set=[this](const char* id,float value){auto* parameter=p->state.getParameter(id);parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(value));parameter->endChangeGesture();};if(selected<=3)set("noiseType",float(selected-1));set("noiseAttackType",selected<=3?0.f:float(selected-3));};timerCallback();startTimerHz(20);
    }
};
class NoiseControlsPanel:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& processor;NoiseSoundChoice type;juce::ComboBox mode;ModSlider level,pitch,air;
    juce::Label title,typeLabel,modeLabel,levelLabel,pitchLabel,airLabel;juce::ToggleButton pink{"PINK"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pinkBinding;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeBinding;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelBinding,pitchBinding,airBinding;
    void timerCallback()override{pitch.setEnabled(processor.state.getRawParameterValue("noiseAttackType")->load()>0);}
public:
    explicit NoiseControlsPanel(SpaceInfinityProcessor& p):processor(p){
        setName("Noise controls panel");setSize(484,120);type.initialise(p);mode.setName("Noise playback mode");mode.addItemList({"Random","Free","Retrigger"},1);
        modeBinding=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"noiseMode",mode);
        level.initialiseModulation(p,"noiseLevel");level.setName("Noise level");level.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);level.setTextBoxStyle(juce::Slider::TextBoxBelow,false,68,18);levelBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,"noiseLevel",level);level.textFromValueFunction=[](double v){return juce::String(v*100,1)+"%";};level.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/100;};level.updateText();level.setDoubleClickReturnValue(true,0);
        pitch.initialiseModulation(p,"noisePitch");pitch.setName("Noise pitch");pitch.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);pitch.setTextBoxStyle(juce::Slider::TextBoxBelow,false,68,18);pitchBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,"noisePitch",pitch);pitch.textFromValueFunction=[](double v){return (v>0?"+":"")+juce::String(v,1)+" st";};pitch.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue();};pitch.setDoubleClickReturnValue(true,0);pitch.updateText();
        air.initialiseModulation(p,"airHighPass");air.setName("Air noise high-pass");
        air.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);air.setTextBoxStyle(juce::Slider::TextBoxBelow,false,68,18);
        airBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,"airHighPass",air);
        air.textFromValueFunction=[](double v){return v<20?juce::String("Off"):juce::String(v,0)+" Hz";};
        air.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue();};
        air.updateText();air.setDoubleClickReturnValue(true,0);
        pink.setTooltip("Choose pink noise for the continuous layer. The noise attack sounds keep their own timbre.");
        pinkBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"airPink",pink);
        addAndMakeVisible(pink);pink.setBounds(10,82,104,24);
        airLabel.setText("AIR HPF",juce::dontSendNotification);
        addAndMakeVisible(air);addAndMakeVisible(airLabel);
        airLabel.setBounds(402,6,72,18);air.setBounds(401,27,72,76);
        title.setText("NOISE & ATTACK",juce::dontSendNotification);typeLabel.setText("SOUND",juce::dontSendNotification);modeLabel.setText("PLAYBACK",juce::dontSendNotification);levelLabel.setText("LEVEL",juce::dontSendNotification);pitchLabel.setText("PITCH",juce::dontSendNotification);
        for(auto* c:std::array<juce::Component*,9>{&title,&typeLabel,&modeLabel,&levelLabel,&pitchLabel,&type,&mode,&level,&pitch})addAndMakeVisible(c);
        title.setBounds(10,6,210,20);typeLabel.setBounds(10,30,112,15);modeLabel.setBounds(134,30,112,15);type.setBounds(10,48,112,25);mode.setBounds(134,48,112,25);levelLabel.setBounds(254,6,72,18);pitchLabel.setBounds(330,6,72,18);level.setBounds(254,27,72,76);pitch.setBounds(330,27,72,76);
        mode.setTooltip("Retrigger repeats the same hit. Free varies it as playback runs. Random varies each new note.");timerCallback();startTimerHz(20);
    }
    void paint(juce::Graphics& g)override{HardwareTheme::module(g,getLocalBounds().toFloat());}
};
class SubPanel:public juce::Component {
    SpaceInfinityProcessor& p;
    juce::ToggleButton on{"SUB"};
    juce::ComboBox wave;
    ModSlider level,octave,pan,weight;
    juce::Label label,octaveValue;
    juce::AudioProcessorValueTreeState::ButtonAttachment onBind;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment waveBind;
    juce::AudioProcessorValueTreeState::SliderAttachment levelBind,octaveBind,panBind,weightBind;
public:
    explicit SubPanel(SpaceInfinityProcessor& processor):
        p(processor),onBind(p.state,"subEnabled",on),waveBind(p.state,"subWave",wave),
        levelBind(p.state,"subLevel",level),octaveBind(p.state,"subOctave",octave),
        panBind(p.state,"subPan",pan),weightBind(p.state,"lowWeight",weight){
        setName("Sub oscillator");
        pan.initialiseModulation(p,"subPan");
        pan.setName("Sub pan");
        pan.textFromValueFunction=[](double value){
            return std::abs(value)<.005?juce::String("C"):juce::String(std::abs(value)*100,0)+(value<0?" L":" R");
        };
        pan.valueFromTextFunction=[](const juce::String& text){
            return text.containsIgnoreCase("C")?0:text.getDoubleValue()*(text.containsIgnoreCase("L")?-1:1)/100;
        };
        pan.setTooltip("Sub stereo pan");
        wave.addItemList({"Sine","Triangle","Saw","Pulse","Narrow pulse","Rounded saw"},1);
        wave.setSelectedItemIndex(int(p.state.getRawParameterValue("subWave")->load()),juce::dontSendNotification);
        level.initialiseModulation(p,"subLevel");
        level.setName("Sub level");
        weight.initialiseModulation(p,"lowWeight");
        weight.setName("Low Weight");
        weight.setTooltip("Adds a centred low shelf and a pitch-tracked octave below the oscillators. Works independently of Sub.");
        for(auto* slider:{&level,&weight}){
            slider->textFromValueFunction=[](double value){return juce::String(value*100,0)+"%";};
            slider->valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};
        }
        for(auto* slider:{&pan,&level,&weight}){
            slider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider->setTextBoxStyle(juce::Slider::TextBoxBelow,false,48,14);
            slider->updateText();
            addAndMakeVisible(*slider);
        }
        octave.initialiseModulation(p,"subOctave");
        octave.setName("Sub octave");
        octave.setTooltip("Step the Sub oscillator up or down by one octave.");
        octave.setSliderStyle(juce::Slider::IncDecButtons);
        octave.setTextBoxStyle(juce::Slider::NoTextBox,true,0,0);
        octaveValue.setName("Sub octave value");
        octaveValue.setFont(instrument::digital(12));
        octaveValue.setJustificationType(juce::Justification::centred);
        octaveValue.setBorderSize(juce::BorderSize<int>(0));
        octaveValue.setInterceptsMouseClicks(false,false);
        octave.onValueChange=[this]{
            octaveValue.setText(juce::String(juce::roundToInt(octave.getValue())),juce::dontSendNotification);
        };
        octave.onValueChange();
        label.setFont(instrument::body(9));
        for(juce::Component* component:std::array<juce::Component*,5>{&on,&wave,&octave,&label,&octaveValue})
            addAndMakeVisible(component);
    }
    void setOscillatorControlsEnabled(bool enabled){
        for(juce::Component* component:std::array<juce::Component*,6>{&on,&wave,&octave,&pan,&level,&octaveValue})
            component->setEnabled(enabled);
    }
    void resized()override{
        auto area=getLocalBounds().reduced(4,0);
        auto header=area.removeFromTop(22);
        on.setBounds(header.removeFromLeft(juce::jlimit(32,51,getWidth()/4)));
        header.removeFromLeft(4);
        const bool tall=getHeight()>110;
        wave.setBounds(tall?header:header.withTrimmedRight(44));
        pan.setVisible(tall);
        area.removeFromTop(2);
        auto octaveArea=tall?area.removeFromTop(41):area.removeFromLeft(48);
        label.setText(tall?"OCTAVE":"OCT",juce::dontSendNotification);
        label.setBounds(octaveArea.removeFromTop(12).removeFromLeft(tall?64:48));
        auto stepper=octaveArea.removeFromTop(22).removeFromLeft(tall?72:46);
        octaveValue.setBounds(stepper.removeFromLeft(tall?28:18));
        octave.setBounds(stepper);
        area.removeFromTop(12);
        const int cell=area.getWidth()/(tall?3:2);
        for(auto* slider:{&pan,&level,&weight}){
            if(!slider->isVisible())continue;
            auto bounds=area.removeFromLeft(cell).reduced(1,0);
            slider->setTextBoxStyle(juce::Slider::TextBoxBelow,false,juce::jmax(12,juce::jmin(48,bounds.getWidth())),12);
            slider->setBounds(bounds);
        }
    }
    void paint(juce::Graphics& g)override{
        HardwareTheme::module(g,getLocalBounds().toFloat());
        g.setFont(instrument::body(9));
        g.setColour(juce::Colour(0xffdbd6df));
        const auto draw=[&](const char* text,const ModSlider& slider){
            const auto bounds=slider.getBounds();
            g.drawFittedText(text,bounds.withY(bounds.getY()-12).withHeight(12),juce::Justification::centred,1,.72f);
        };
        if(pan.isVisible())draw("PAN",pan);draw("LEVEL",level);draw("WEIGHT",weight);
    }
};
class MasterReadout:public juce::Component,public juce::SettableTooltipClient {
public:float peak=0,maximum=0;bool clip=false,cleanSafety=false;std::function<void()> reset;
    MasterReadout(){setName("Master peak and headroom");setMouseCursor(juce::MouseCursor::PointingHandCursor);}
    void mouseMove(const juce::MouseEvent&)override{maximum=std::max(maximum,peak);setTooltip("Output peak: "+juce::String(juce::Decibels::gainToDecibels(peak,-100.f),1)+" dBFS. Highest observed: "+juce::String(juce::Decibels::gainToDecibels(maximum,-100.f),1)+" dBFS. Click to reset peak memory. Leave headroom for chords and macro changes.");}
    void mouseDown(const juce::MouseEvent&)override{maximum=peak;if(reset)reset();repaint();}
    void paint(juce::Graphics& g)override{HardwareTheme::display(g,getLocalBounds().toFloat().reduced(2));g.setColour(juce::Colour(clip?0xffff6b6b:0xffc5d5df));g.setFont(instrument::heading(10));g.drawText(clip?(cleanSafety?"LIMIT":"CLIP"):(peak>.00001f?juce::String(juce::Decibels::gainToDecibels(peak),1):"-inf")+" dB",getLocalBounds().reduced(3),juce::Justification::centred);}
};
