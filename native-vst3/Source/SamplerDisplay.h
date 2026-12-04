#pragma once
#include "PluginProcessor.h"
#include "HardwareTheme.h"
#include "TimingReadout.h"

class SamplerDisplay final : public juce::Component,public juce::FileDragAndDropTarget,public juce::SettableTooltipClient {
public:
    enum Action { Full=1,FitTrim,ZoomIn,ZoomOut,Onset,ZeroStart,ZeroEnd,ResetTrim,CopyTrim,PasteTrim,Undo,Redo,Loop,Reverse,Fade5,Fade10,Fade25,Freeze=101,Gain1,Gain2,Gain4,Window10,Window30,Window100,CopyStats,ViewMono,ViewLeft,ViewRight };
    SamplerDisplay(SpaceInfinityProcessor& p,bool live):processor(p),output(live){setName(live?"Live post-FX output waveform":"Loaded sample waveform — drag trim markers; drop WAV to load");setWantsKeyboardFocus(true);setTooltip(live?"Live output. Right-click for freeze, visual gain and time window. Space freezes the display only; Alt-wheel changes its time window.":"Drag IN/OUT handles; Shift = fine. Alt-wheel zooms, Shift-wheel or middle-drag pans. Right-click for onset, zero crossings and trim history. S/E select a handle; arrows nudge by samples.");}
    juce::Rectangle<float> plotBounds()const{return getLocalBounds().toFloat().reduced(5,4).withTrimmedTop(15).withTrimmedBottom(13);}
    void paint(juce::Graphics& g)override{
        const auto bounds=getLocalBounds().toFloat().reduced(3);HardwareTheme::display(g,bounds);const auto r=plotBounds();if(r.getWidth()<2||r.getHeight()<2)return;
        if(output){paintScope(g,r);return;}
        syncContext();const bool reverse=value("sampleReverse")>.5f;
        processor.sampleView(int(value("source")),cache,reverse?1-viewStart-viewSpan:viewStart,reverse?1-viewStart:viewStart+viewSpan);
        const auto source=int(value("source"));const auto title=source==3||source==4?processor.state.state.getProperty("sampleName","IMPORTED WAV").toString():processor.sourceNames()[juce::jlimit(0,processor.sourceNames().size()-1,source)];
        g.setFont(instrument::body(10));g.setColour(instrument::colour(instrument::text));g.drawText(title,7,3,juce::jmax(1,getWidth()-130),12,juce::Justification::centredLeft);
        g.setFont(instrument::digital(9));g.setColour(instrument::colour(instrument::secondary));g.drawText(juce::String(cache.rate/1000,1)+"k / "+juce::String(cache.channels)+"ch",getWidth()-122,3,115,12,juce::Justification::centredRight);
        if(cache.samples<2){g.drawText("DROP A WAV HERE",r,juce::Justification::centred);if(fileHover){g.setColour(HardwareTheme::activeLight());g.drawRoundedRectangle(bounds.reduced(1),2,2);}return;}
        const float first=xFor(value("sampleStart")),last=xFor(value("sampleEnd"));
        g.setColour(juce::Colour(0x2476ceff));g.fillRect(r.getIntersection({std::min(first,last),r.getY(),std::abs(last-first),r.getHeight()}));
        g.setColour(juce::Colour(0xff333c43));g.drawHorizontalLine(juce::roundToInt(r.getCentreY()),r.getX(),r.getRight());
        {juce::Graphics::ScopedSaveState clip(g);g.reduceClipRegion(r.toNearestInt());for(int i=0;i<512;++i){const int index=reverse?511-i:i;const float x=r.getX()+r.getWidth()*i/511,physical=reverse?1-(viewStart+viewSpan*i/511):viewStart+viewSpan*i/511;
            g.setColour(juce::Colour(physical>=value("sampleStart")&&physical<=value("sampleEnd")?0xff76ceff:0xff4f5963));g.drawVerticalLine(juce::roundToInt(x),r.getCentreY()-cache.high[size_t(index)]*r.getHeight()*.48f,r.getCentreY()-cache.low[size_t(index)]*r.getHeight()*.48f);}
            const float onset=xFor(cache.onset);if(onset>=r.getX()&&onset<=r.getRight()){g.setColour(juce::Colour(0x88d2b15c));const float dash[]{2,3};g.drawDashedLine({onset,r.getY(),onset,r.getBottom()},dash,2,.7f);}
            const float head=processor.samplePlayhead();if(head>=0){g.setColour(juce::Colour(0xffecf8ff));g.drawVerticalLine(juce::roundToInt(xFor(head)),r.getY(),r.getBottom());}}
        marker(g,r,first,true);marker(g,r,last,false);
        g.setFont(instrument::digital(8.5f));g.setColour(instrument::colour(instrument::secondary));const double duration=cache.samples/cache.rate;
        g.drawText(timingui::duration(duration*physicalAt(r.getX())),int(r.getX()),int(r.getBottom()+2),70,10,juce::Justification::centredLeft);
        g.drawText("TRIM "+timingui::duration(duration*(value("sampleEnd")-value("sampleStart"))),int(r.getX()+70),int(r.getBottom()+2),juce::jmax(1,int(r.getWidth()-140)),10,juce::Justification::centred);
        g.drawText(timingui::duration(duration*physicalAt(r.getRight())),int(r.getRight()-70),int(r.getBottom()+2),70,10,juce::Justification::centredRight);
        if(fileHover){g.setColour(HardwareTheme::activeLight());g.drawRoundedRectangle(bounds.reduced(1),2,2);}
        if(hasKeyboardFocus(false)){g.setColour(HardwareTheme::activeLight().withAlpha(.45f));g.drawRoundedRectangle(bounds.reduced(1),2,.7f);}
    }
    void performAction(int action){
        if(output){if(action==Freeze)frozen=!frozen;else if(action>=Gain1&&action<=Gain4)visualGain=action==Gain1?1.f:action==Gain2?2.f:4.f;else if(action>=Window10&&action<=Window100)set("scopeWindow",action==Window10?.01f:action==Window30?.03f:.1f);else if(action==CopyStats)juce::SystemClipboard::copyTextToClipboard(scopeStats());else if(action>=ViewMono&&action<=ViewRight)scopeChannel=action-ViewMono-1;repaint();return;}
        syncContext();refresh();
        if(action==Full)setView(0,1);else if(action==FitTrim){const double a=value("sampleStart"),b=value("sampleEnd"),span=juce::jlimit(1./16,1.,(b-a)*1.1);setView((value("sampleReverse")>.5f?1-(a+b)*.5:(a+b)*.5)-span*.5,span);}
        else if(action==ZoomIn||action==ZoomOut)zoom(action==ZoomIn?2:.5,plotBounds().getCentreX());
        else if(action==CopyTrim){copied={value("sampleStart"),value("sampleEnd")};hasCopied=true;}
        else if(action==Undo||action==Redo){finish();auto& from=action==Undo?undos:redos;auto& to=action==Undo?redos:undos;if(!from.empty()){to.push_back(snapshot());const auto s=from.back();from.pop_back();restore(s);}}
        else {checkpoint();if(action==Onset)setTrim(cache.onset,value("sampleEnd"));else if(action==ZeroStart)setTrim(processor.nearestSampleZero(int(value("source")),value("sampleStart")),value("sampleEnd"));else if(action==ZeroEnd)setTrim(value("sampleStart"),processor.nearestSampleZero(int(value("source")),value("sampleEnd")));else if(action==ResetTrim)setTrim(0,1);else if(action==PasteTrim&&hasCopied)setTrim(copied[0],copied[1]);else if(action==Loop)set("sampleLoop",value("sampleLoop")>.5f?0:1);else if(action==Reverse)set("sampleReverse",value("sampleReverse")>.5f?0:1);else if(action>=Fade5&&action<=Fade25){set("sampleLoopFade",action==Fade5?5:action==Fade10?10:25);set("sampleLoop",1); }}
        repaint();
    }
    bool isInterestedInFileDrag(const juce::StringArray& files)override{return !output&&files.size()==1&&files[0].endsWithIgnoreCase(".wav");}
    void fileDragEnter(const juce::StringArray& files,int,int)override{fileHover=isInterestedInFileDrag(files);repaint();}
    void fileDragExit(const juce::StringArray&)override{fileHover=false;repaint();}
    void filesDropped(const juce::StringArray& files,int,int)override{fileHover=false;if(!isInterestedInFileDrag(files))return;const auto result=processor.importSample(juce::File(files[0]));if(result.failed())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Sample",result.getErrorMessage());else{context.clear();setView(0,1);}repaint();}
    void mouseMove(const juce::MouseEvent& e)override{if(output){setTooltip(scopeStats()+". Space: freeze display. Alt-wheel: time window. Right-click: scope tools.");return;}if(cache.rate>0){const double duration=cache.samples/cache.rate;setTooltip("At "+timingui::duration(physicalAt(e.position.x)*duration)+" · IN "+timingui::duration(value("sampleStart")*duration)+" · OUT "+timingui::duration(value("sampleEnd")*duration)+" · total "+timingui::duration(duration)+". Shift-drag: fine; Alt-wheel: zoom; right-click: sample tools.");}}
    void mouseDown(const juce::MouseEvent& e)override{
        if(e.mods.isPopupMenu()){finish();showMenu();return;}if(output)return;syncContext();refresh();if(cache.samples<2||!plotBounds().contains(e.position))return;
        finish();dragBefore=snapshot();dragX=e.position.x;panStart=viewStart;panning=e.mods.isMiddleButtonDown();if(panning)return;
        selectedStart=std::abs(e.position.x-xFor(value("sampleStart")))<=std::abs(e.position.x-xFor(value("sampleEnd")));dragging=true;dragValue=value(selectedStart?"sampleStart":"sampleEnd");processor.state.getParameter(selectedStart?"sampleStart":"sampleEnd")->beginChangeGesture();
    }
    void mouseDrag(const juce::MouseEvent& e)override{
        if(panning){setView(panStart-(e.position.x-dragX)/plotBounds().getWidth()*viewSpan,viewSpan);repaint();return;}if(!dragging)return;
        if(!changed&&std::abs(e.position.x-dragX)>.25f){checkpoint();changed=true;}
        const float direction=value("sampleReverse")>.5f?-1.f:1.f;const float at=dragValue+direction*(e.position.x-dragX)/plotBounds().getWidth()*float(viewSpan)*(e.mods.isShiftDown()?.1f:1.f);writeHandle(at);repaint();
    }
    void mouseUp(const juce::MouseEvent&)override{finish();}
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)override{
        if(output){if(e.mods.isAltDown())set("scopeWindow",juce::jlimit(.005f,.15f,value("scopeWindow")*std::exp(-wheel.deltaY*(e.mods.isShiftDown()?.2f:2.f))));else juce::Component::mouseWheelMove(e,wheel);}
        else if(e.mods.isAltDown())zoom(std::exp(wheel.deltaY*2),e.position.x);else if(e.mods.isShiftDown())setView(viewStart-(wheel.deltaY+wheel.deltaX)*viewSpan*.2,viewSpan);else juce::Component::mouseWheelMove(e,wheel);repaint();
    }
    bool keyPressed(const juce::KeyPress& key)override{
        const int code=key.getKeyCode();if(code==juce::KeyPress::escapeKey&&dragging){writeHandle(dragBefore[selectedStart?0:1]);if(changed&&!undos.empty())undos.pop_back();finish();repaint();return true;}
        if(output){if(code==juce::KeyPress::spaceKey){performAction(Freeze);return true;}if(code=='0'){performAction(Gain1);return true;}return false;}
        if(key.getModifiers().isCommandDown()){if(code=='Z'){performAction(key.getModifiers().isShiftDown()?Redo:Undo);return true;}if(code=='Y'){performAction(Redo);return true;}if(code=='C'){performAction(CopyTrim);return true;}if(code=='V'){performAction(PasteTrim);return true;}}
        if(code=='S'){finish();selectedStart=true;repaint();return true;}if(code=='E'){finish();selectedStart=false;repaint();return true;}if(code=='0'){performAction(Full);return true;}if(code=='+'||code=='='){performAction(ZoomIn);return true;}if(code=='-'){performAction(ZoomOut);return true;}if(code=='L'){performAction(Loop);return true;}if(code=='R'){performAction(Reverse);return true;}
        if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey){refresh();if(cache.samples<2)return true;checkpoint();float at=value(selectedStart?"sampleStart":"sampleEnd");const float step=float(key.getModifiers().isShiftDown()?10:1)/float(cache.samples-1);if(code==juce::KeyPress::homeKey)at=selectedStart?0:value("sampleStart")+gap();else if(code==juce::KeyPress::endKey)at=selectedStart?value("sampleEnd")-gap():1;else at+=(code==juce::KeyPress::leftKey?-step:step)*(value("sampleReverse")>.5f?-1.f:1.f);auto* a=processor.state.getParameter(selectedStart?"sampleStart":"sampleEnd");a->beginChangeGesture();writeHandle(at);a->endChangeGesture();repaint();return true;}return false;
    }
    ~SamplerDisplay()override{finish();}
private:
    using Snapshot=std::array<float,5>;
    SpaceInfinityProcessor& processor;bool output=false,dragging=false,selectedStart=true,panning=false,changed=false,fileHover=false,frozen=false;double viewStart=0,viewSpan=1,panStart=0;float dragX=0,dragValue=0,visualGain=1,capturedWindow=.03f;juce::String context;Snapshot dragBefore{};std::vector<Snapshot> undos,redos;SpaceInfinityProcessor::SampleView cache;std::array<float,1024> scope{};std::array<float,2> scopeLevels{};std::array<std::array<float,1024>,3> scopeViews{};int scopeChannel=-1;
    inline static std::array<float,2> copied{};inline static bool hasCopied=false;
    float value(const char* id)const{return processor.state.getRawParameterValue(id)->load();}
    void set(const char* id,float v){auto* p=processor.state.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}
    void refresh(){processor.sampleView(int(value("source")),cache);}
    void syncContext(){const auto key=juce::String(value("source"))+"|"+processor.state.state.getProperty("sampleName").toString()+"|"+processor.selectedPresetKey();if(context!=key){finish();context=key;undos.clear();redos.clear();setView(0,1);}}
    Snapshot snapshot()const{return {value("sampleStart"),value("sampleEnd"),value("sampleLoopFade"),value("sampleReverse"),value("sampleLoop")};}
    void checkpoint(){undos.push_back(snapshot());if(undos.size()>32)undos.erase(undos.begin());redos.clear();}
    void restore(const Snapshot& s){const char* ids[]{"sampleStart","sampleEnd","sampleLoopFade","sampleReverse","sampleLoop"};for(int i=0;i<5;++i)set(ids[i],s[size_t(i)]);}
    float gap()const{return juce::jmin(1.f,2.f/juce::jmax(2,cache.samples));}
    void setTrim(float a,float b){a=juce::jlimit(0.f,juce::jmax(0.f,b-gap()),a);b=juce::jlimit(juce::jmin(1.f,a+gap()),1.f,b);set("sampleStart",a);set("sampleEnd",b);}
    void writeHandle(float at){auto* p=processor.state.getParameter(selectedStart?"sampleStart":"sampleEnd");at=selectedStart?juce::jlimit(0.f,juce::jmax(0.f,value("sampleEnd")-gap()),at):juce::jlimit(juce::jmin(1.f,value("sampleStart")+gap()),1.f,at);p->setValueNotifyingHost(p->convertTo0to1(at));}
    void setView(double start,double span){viewSpan=juce::jlimit(1./16,1.,span);viewStart=juce::jlimit(0.,1-viewSpan,start);}
    void zoom(double factor,float at){const auto r=plotBounds();const double t=juce::jlimit(0.,1.,double((at-r.getX())/r.getWidth())),span=juce::jlimit(1./16,1.,viewSpan/factor);setView(viewStart+viewSpan*t-span*t,span);repaint();}
    float physicalAt(float x)const{const auto r=plotBounds();const float t=float(viewStart+juce::jlimit(0.,1.,double((x-r.getX())/r.getWidth()))*viewSpan);return value("sampleReverse")>.5f?1-t:t;}
    float xFor(float position)const{const float t=value("sampleReverse")>.5f?1-position:position;const auto r=plotBounds();return r.getX()+float((t-viewStart)/viewSpan)*r.getWidth();}
    void finish(){if(dragging)processor.state.getParameter(selectedStart?"sampleStart":"sampleEnd")->endChangeGesture();dragging=panning=changed=false;}
    void marker(juce::Graphics& g,juce::Rectangle<float> r,float x,bool start){if(x<r.getX()-.5f||x>r.getRight()+.5f)return;g.setColour((start==selectedStart?HardwareTheme::activeLight():juce::Colour(0xffd7e6ee)));g.drawVerticalLine(juce::roundToInt(x),r.getY(),r.getBottom());juce::Path handle;handle.addTriangle(x-4,r.getY(),x+4,r.getY(),x,r.getY()+6);g.fillPath(handle);g.setFont(instrument::heading(8));g.drawText(start?"IN":"OUT",juce::Rectangle<float>(juce::jlimit(r.getX(),r.getRight()-22,x+3),r.getY()+1,22,10),juce::Justification::centredLeft);}
    juce::String scopeStats()const{return "Stereo peak "+juce::String(juce::Decibels::gainToDecibels(scopeLevels[0],-100.f),1)+" dBFS / RMS "+juce::String(juce::Decibels::gainToDecibels(scopeLevels[1],-100.f),1)+" dBFS / "+timingui::duration(capturedWindow);}
    void paintScope(juce::Graphics& g,juce::Rectangle<float> r){if(!frozen){capturedWindow=value("scopeWindow");scopeViews[0]=processor.outputScope();scopeViews[1]=processor.outputScope(false,0);scopeViews[2]=processor.outputScope(false,1);scopeLevels=processor.outputScopeLevels();}scope=scopeViews[size_t(scopeChannel+1)];g.setFont(instrument::body(10));g.setColour(instrument::colour(instrument::text));g.drawText(juce::String(frozen?"FROZEN OUTPUT":"LIVE OUTPUT / POST FX")+(scopeChannel==0?" / LEFT":scopeChannel==1?" / RIGHT":" / MONO")+(visualGain>1?"  x"+juce::String(visualGain,0):""),7,3,getWidth()-14,12,juce::Justification::centredLeft);g.setColour(juce::Colour(0xff303c44));for(int i=0;i<=4;++i)g.drawHorizontalLine(juce::roundToInt(r.getY()+r.getHeight()*i/4),r.getX(),r.getRight());{juce::Graphics::ScopedSaveState clip(g);g.reduceClipRegion(r.toNearestInt());juce::Path path;float peak=0;for(int i=0;i<1024;++i){const float x=r.getX()+r.getWidth()*i/1023,y=r.getCentreY()-scope[size_t(i)]*visualGain*r.getHeight()*.48f;peak=std::max(peak,std::abs(scope[size_t(i)]));if(i==0)path.startNewSubPath(x,y);else path.lineTo(x,y);if(std::abs(scope[size_t(i)])>=.999f){g.setColour(instrument::colour(instrument::clip));g.drawVerticalLine(juce::roundToInt(x),r.getY(),r.getBottom());}}g.setColour(HardwareTheme::activeLight());g.strokePath(path,juce::PathStrokeType(1.25f));if(peak<.00001f){g.setFont(instrument::heading(9));g.setColour(instrument::colour(instrument::secondary));g.drawText(scopeLevels[0]<.00001f?"SILENT":scopeChannel<0?"STEREO CANCELLATION IN MONO VIEW":"QUIET CHANNEL",r,juce::Justification::centred);}
        }g.setFont(instrument::digital(8.5f));g.setColour(instrument::colour(instrument::secondary));g.drawText(scopeStats(),5,int(r.getBottom()+2),getWidth()-10,10,juce::Justification::centred);}
    void showMenu(){juce::PopupMenu menu;if(output){menu.addItem(Freeze,frozen?"Resume live display":"Freeze display (audio keeps playing)");menu.addSeparator();menu.addItem(Gain1,"Visual gain 1x",true,visualGain==1);menu.addItem(Gain2,"Visual gain 2x",true,visualGain==2);menu.addItem(Gain4,"Visual gain 4x",true,visualGain==4);menu.addSeparator();menu.addItem(Window10,"10 ms window");menu.addItem(Window30,"30 ms window");menu.addItem(Window100,"100 ms window");menu.addItem(CopyStats,"Copy peak / RMS / time readout");menu.addSeparator();menu.addItem(ViewMono,"Mono sum",true,scopeChannel<0);menu.addItem(ViewLeft,"Left channel",true,scopeChannel==0);menu.addItem(ViewRight,"Right channel",true,scopeChannel==1);}else{menu.addItem(Full,"Show whole sample");menu.addItem(FitTrim,"Zoom to trim");menu.addItem(ZoomIn,"Zoom in");menu.addItem(ZoomOut,"Zoom out");menu.addSeparator();menu.addItem(Onset,"Move IN to detected onset");menu.addItem(ZeroStart,"Snap IN to nearby zero crossing");menu.addItem(ZeroEnd,"Snap OUT to nearby zero crossing");menu.addItem(ResetTrim,"Reset trim to whole sample");menu.addSeparator();menu.addItem(CopyTrim,"Copy trim");menu.addItem(PasteTrim,"Paste trim",hasCopied);menu.addItem(Undo,"Undo sample edit",!undos.empty());menu.addItem(Redo,"Redo sample edit",!redos.empty());menu.addSeparator();menu.addItem(Loop,"Loop",true,value("sampleLoop")>.5f);menu.addItem(Reverse,"Reverse",true,value("sampleReverse")>.5f);juce::PopupMenu fades;fades.addItem(Fade5,"5 ms — tight");fades.addItem(Fade10,"10 ms — smooth");fades.addItem(Fade25,"25 ms — pad / choir");menu.addSubMenu("Loop crossfade (enables loop)",fades);}juce::Component::SafePointer<SamplerDisplay> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe](int action){if(safe&&action)safe->performAction(action);});}
};
