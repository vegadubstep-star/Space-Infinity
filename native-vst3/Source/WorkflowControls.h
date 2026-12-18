#pragma once
#include "PluginProcessor.h"
#include "PrecisionSlider.h"
#include "PopupScope.h"
#include "ControlGeometry.h"
#include "VisualStyle.h"
#include "ControlHelp.h"
#include "ModulationInspector.h"
#include "ModulationAffordance.h"
class ModSlider:public PrecisionSlider,public juce::DragAndDropTarget {
    struct Assignment {juce::String title,depth;int source,slot;bool legacy;
        juce::String description()const{return legacy?(source==7?juce::String("INFINITY:ENV:0"):source<4?"INFINITY:PERFORMANCE:"+juce::String(source):"INFINITY:LFO:"+juce::String(source-4)):(source==9?juce::String("INFINITY:ENV:0"):source==10?juce::String("INFINITY:MACRO:3"):source<3?"INFINITY:MACRO:"+juce::String(source):source<6?"INFINITY:LFO:"+juce::String(source-3):"INFINITY:PERFORMANCE:"+juce::String(source-6));}
    };
    struct Amount:public juce::Component {
        juce::Label title;PrecisionSlider slider;juce::TextButton zero{"ZERO"},remove{"REMOVE"};
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> binding;
        Amount(SpaceInfinityProcessor& p,const juce::String& id,const juce::String& caption,std::function<void()> erase){setSize(310,130);title.setText(caption,juce::dontSendNotification);title.setBounds(10,5,290,28);slider.setBounds(10,38,290,38);slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,76,25);slider.setSliderStyle(juce::Slider::LinearHorizontal);binding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,slider);slider.setName("Modulation amount");slider.setControlProfile(id,"Modulation depth");slider.setModulationAmountPrecision(caption);slider.setMouseDragSensitivity(350);slider.textFromValueFunction=[](double v){return (v>0?"+":"")+juce::String(v*100,2)+" %";};slider.valueFromTextFunction=[](const juce::String& s){return s.getDoubleValue()/100;};slider.updateText();zero.setBounds(10,89,90,27);remove.setBounds(190,89,110,27);zero.onClick=[this]{slider.setValue(0,juce::sendNotificationSync);};remove.onClick=std::move(erase);addAndMakeVisible(title);addAndMakeVisible(slider);addAndMakeVisible(zero);addAndMakeVisible(remove);}
        void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff202429));}
    };
    SpaceInfinityProcessor* processor=nullptr;juce::String id;int target=-1,legacyTarget=-1;bool hovering=false;juce::RangedAudioParameter* draggedAmount=nullptr;float amountStart=0;juce::Point<float> amountScreen;bool amountCancelled=false,polarityClickPending=false;float amountOriginal=0;
    juce::RangedAudioParameter* displayedAmount=nullptr;juce::String displayedTag;
    modulationui::Affordance depthAffordance(){
        auto b=getLookAndFeel().getSliderLayout(*this).sliderBounds;
        return modulationui::affordance(*this,isRotary()?instrument::knobRadius(*this,float(b.getWidth()),float(b.getHeight()))*1.13f:-1.f);
    }
    juce::String destinationName()const{if(processor)if(auto* p=processor->state.getParameter(id))return p->getName(160);return getName();}
    void clearGesture(){polarityClickPending=false;if(draggedAmount){draggedAmount->endChangeGesture();draggedAmount=nullptr;juce::Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);amountCancelled=true;}}
    void setDepth(const Assignment& a,float value){if(auto* p=processor->state.getParameter(a.depth)){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(-1.f,1.f,value)));p->endChangeGesture();repaint();}}
    std::unique_ptr<juce::Component> amount;std::unique_ptr<juce::CallOutBox> popup;
    std::vector<Assignment> assignments()const{
        std::vector<Assignment> result;if(!processor||(target<0&&legacyTarget<=0))return result;
        if(target>=0&&processor->hasFlexibleModulationRoutes())for(int s=0;s<11;++s)for(int slot=0;slot<16;++slot)if(processor->flexibleSourceTarget(s,slot)==target)result.push_back({s==9?juce::String("Amp envelope"):s==10?processor->state.state.getProperty("macroLabel3","Macro 4").toString():s>=6?processor->macroNames()[s-6]:s<3?processor->state.state.getProperty("macroLabel"+juce::String(s),"Macro "+juce::String(s+4)).toString():"LFO "+juce::String(s-2),processor->flexibleDepthId(s,slot),s,slot,false});
        const int legacy=legacyTarget;if(legacy>0)for(int s=0;s<8;++s)for(int slot=0;slot<3;++slot)if(int(processor->state.getRawParameterValue(processor->modulationRouteId(s,slot,false))->load())==legacy){const auto name=s<4?processor->macroNames()[s]:s==7?juce::String("Amp envelope"):"LFO "+juce::String(s-3);result.push_back({name,processor->modulationRouteId(s,slot,true),s,slot,true});}return result;
    }
    Assignment active(const std::vector<Assignment>& routes)const{const auto selected=getTopLevelComponent()->getProperties()["selectedModSource"].toString();for(const auto& a:routes)if(a.description()==selected)return a;return routes.front();}
    bool bipolar(const Assignment& a)const{const auto key=SpaceInfinityProcessor::modulationPolarityId(a.source,a.slot,a.legacy);if(key.isEmpty())return false;const int mode=int(processor->state.getRawParameterValue(key)->load());return a.legacy?(mode==2||(mode==0&&a.source<7&&legacyTarget==25)):mode!=0;}
    void togglePolarity(const Assignment& a){const auto key=SpaceInfinityProcessor::modulationPolarityId(a.source,a.slot,a.legacy);if(key.isEmpty())return;auto* p=processor->state.getParameter(key);const float next=bipolar(a)?(a.legacy?1.0f:0.0f):(a.legacy?2.0f:1.0f);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(next));p->endChangeGesture();repaint();}
    double rangePosition(const Assignment& a,float sourceValue=1){auto* parameter=processor->state.getParameter(id);const float depth=processor->state.getRawParameterValue(a.depth)->load()*sourceValue;const float base=float(getValue());float value=base;
        if(!a.legacy)value=parameter->convertFrom0to1(juce::jlimit(0.0f,1.0f,parameter->convertTo0to1(base)+depth));
        else {const int t=legacyTarget;if(t==1||t==9||t==15||t==18||t==21||t==22)value=base*std::exp2(depth*2);else if(t==4)value=base*std::exp2(depth*3);else value=base+depth*(t==2?.02f:t==3||t==6||t==7||t==8||t==10?.4f:t==5?.45f:t==23||t==24?1:t==25?4:.5f);}
        return valueToProportionOfLength(juce::jlimit(float(getMinimum()),float(getMaximum()),value));}
    void select(const Assignment& a){getProperties().set("selectedModDepth",a.depth);getTopLevelComponent()->getProperties().set("selectedModSource",a.description());getTopLevelComponent()->repaint();}
    juce::String amountText(const Assignment& a)const{const float value=processor->state.getRawParameterValue(a.depth)->load();return (value>0?"+":"")+juce::String(value*100,2)+"%";}
    void erase(const Assignment& a){if(a.legacy){auto* parameter=processor->state.getParameter(processor->modulationRouteId(a.source,a.slot,false));parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(0));parameter->endChangeGesture();}else processor->assignFlexibleSource(a.source,a.slot,-1);if(popup)popup->dismiss();repaint();}
    void bypass(const Assignment& a){const auto key="bypassed_"+a.depth;auto* parameter=processor->state.getParameter(a.depth);const float current=processor->state.getRawParameterValue(a.depth)->load();float next=0;if(current!=0)processor->state.state.setProperty(key,current,nullptr);else {next=float(processor->state.state.getProperty(key,.25f));processor->state.state.removeProperty(key,nullptr);}parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(next));parameter->endChangeGesture();repaint();}
public:
    void setEditedValue(double value){commitEditedValue(value);}
    ModSlider(){
        setWantsKeyboardFocus(true);
        setScrollWheelEnabled(true);
        setMouseDragSensitivity(350);
        setPopupDisplayEnabled(true,false,nullptr);
    }
    bool keyPressed(const juce::KeyPress& key)override{
        if(draggedAmount&&key.getKeyCode()==juce::KeyPress::escapeKey){
            draggedAmount->setValueNotifyingHost(draggedAmount->convertTo0to1(amountOriginal));draggedAmount->endChangeGesture();draggedAmount=nullptr;
            juce::Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);amountCancelled=true;polarityClickPending=false;repaint();return true;
        }
        return draggedAmount?false:PrecisionSlider::keyPressed(key);
    }
    void initialiseModulation(SpaceInfinityProcessor& p,const juce::String& parameter){if(processor!=&p||id!=parameter){clearGesture();closeAmountPopup();displayedAmount=nullptr;displayedTag.clear();hovering=false;}processor=&p;id=parameter;setControlProfile(id,p.state.getParameter(id)->getName(100));target=p.flexibleTargetIndex(id);legacyTarget=p.legacyTargetIndex(id);if(getName().isEmpty())if(auto* a=p.state.getParameter(id))setName(a->getName(80));setTitle(getName());setDescription("Adjust "+getName()+". Enter types a value; Shift and arrows give fine adjustment.");if(auto* a=p.state.getParameter(id))setDoubleClickReturnValue(true,a->convertFrom0to1(a->getDefaultValue()));getProperties().set("modParam",id);getProperties().set("hardwarePrimary",id=="cutoff"||id=="distDrive");}
    bool isModulationDestination()const{return processor&&target>=0;}
    bool isModulationAmountGesture()const{return draggedAmount||amountCancelled;}
    bool isInterestedInDragSource(const SourceDetails& s)override{const auto d=s.description.toString();return isEnabled()&&isModulationDestination()&&(d.startsWith("INFINITY:LFO:")||d.startsWith("INFINITY:MACRO:")||d.startsWith("INFINITY:PERFORMANCE:")||d=="INFINITY:ENV:0");}
    void itemDragEnter(const SourceDetails&)override{hovering=true;repaint();}
    void itemDragExit(const SourceDetails&)override{hovering=false;repaint();}
    void itemDropped(const SourceDetails& s)override{hovering=false;if(isInterestedInDragSource(s)&&processor->dropModulation(s.description.toString(),id)){const auto depth=processor->modulationDepthFor(s.description.toString(),id);for(const auto& a:assignments())if(a.depth==depth){select(a);break;}}repaint();}
    juce::String getTooltip()override{
        auto text=controlhelp::forParameter(id);
        if(text.isEmpty())text=juce::Slider::getTooltip();
        if(text.isEmpty())text=getName();
        // Keep hover help an overview; full actions remain in the right-click menu.
        text+="\nShift-drag for small changes. Right-click for options.";if(isModulationDestination())text+=" Drag an LFO, macro or AMP ENV onto this control.";
        const auto routes=assignments();
        if(!routes.empty()){const auto a=active(routes);text+="\n"+a.title+": "+amountText(a)+". Drag the coloured ring, percentage or lit edge to change its amount.";if(SpaceInfinityProcessor::modulationPolarityId(a.source,a.slot,a.legacy).isNotEmpty())text+=" Shift-Alt-click switches polarity.";}
        return text;
    }
    void closeAmountPopup(juce::Component* keep=nullptr){if(keep&&(keep==this||(popup&&popup->isParentOf(keep))))return;popup.reset();amount.reset();}
    void showInspector(){if(!processor||id.isEmpty())return;if(auto* host=popupHostFor(this))host->dismissPopupsFor(this);popup.reset();amount.reset();amount=std::make_unique<ModulationInspector>(*processor,id);auto* parent=dynamic_cast<juce::Component*>(popupHostFor(this));popup=std::make_unique<juce::CallOutBox>(*amount,parent?parent->getLocalArea(this,getLocalBounds()):getScreenBounds(),parent);popup->setAlwaysOnTop(true);popup->toFront(false);popup->enterModalState(false,nullptr,false);}
    void showAmount(const juce::String& depth,const juce::String& caption){if(!processor||depth.isEmpty())return;if(auto* host=popupHostFor(this))host->dismissPopupsFor(this);for(const auto& a:assignments())if(a.depth==depth){select(a);break;}popup.reset();amount.reset();juce::Component::SafePointer<ModSlider> safe(this);amount=std::make_unique<Amount>(*processor,depth,caption,[safe,depth]{if(safe)for(const auto& a:safe->assignments())if(a.depth==depth){safe->erase(a);break;}});auto* parent=dynamic_cast<juce::Component*>(popupHostFor(this));const auto anchor=parent?parent->getLocalArea(this,getLocalBounds()):getScreenBounds();popup=std::make_unique<juce::CallOutBox>(*amount,anchor,parent);popup->setLookAndFeel(&getLookAndFeel());popup->setAlwaysOnTop(true);popup->toFront(false);popup->enterModalState(false,nullptr,false);}
    void mouseDown(const juce::MouseEvent& e)override{
        if(!isEnabled())return;amountCancelled=false;polarityClickPending=false;
        if(processor)getTopLevelComponent()->getProperties().set("inspectedParameter",id);
        if(processor&&!e.mods.isPopupMenu()){
            const auto routes=assignments();
            if(!routes.empty()&&(e.mods.isAltDown()||modulationui::depthHit(depthAffordance(),e.getEventRelativeTo(this).position))){
                const auto a=active(routes);select(a);draggedAmount=processor->state.getParameter(a.depth);polarityClickPending=e.mods.isShiftDown()&&e.mods.isAltDown()&&SpaceInfinityProcessor::modulationPolarityId(a.source,a.slot,a.legacy).isNotEmpty();
                amountOriginal=amountStart=draggedAmount->convertFrom0to1(draggedAmount->getValue());amountScreen=e.eventComponent->localPointToGlobal(e.position);
                draggedAmount->beginChangeGesture();e.source.enableUnboundedMouseMovement(true,false);repaint();return;
            }
        }
        if(!processor||!e.mods.isPopupMenu()){PrecisionSlider::mouseDown(e);return;}if(auto* host=popupHostFor(this))host->dismissPopupsFor(this);closeAmountPopup();const auto routes=assignments();juce::PopupMenu menu;menu.addItem(2,"Reset control");menu.addItem(3,"Type value...");menu.addItem(4,"Copy value");menu.addItem(5,"Paste value");menu.addItem(6,"Modulation inspector...");const auto selectedDepth=routes.empty()?juce::String{}:active(routes).depth;if(selectedDepth.isNotEmpty()){menu.addItem(7,"Zero selected modulation");menu.addItem(8,"Invert selected modulation");menu.addItem(9,"Remove selected modulation");}menu.addSeparator();for(size_t i=0;i<routes.size();++i){menu.addItem(100+int(i),routes[i].title+" amount...");menu.addItem(2000+int(i),"Invert "+routes[i].title+" amount");menu.addItem(1000+int(i),"Remove "+routes[i].title);menu.addItem(4000+int(i),(processor->state.getRawParameterValue(routes[i].depth)->load()==0?"Enable ":"Bypass ")+routes[i].title);if(SpaceInfinityProcessor::modulationPolarityId(routes[i].source,routes[i].slot,routes[i].legacy).isNotEmpty())menu.addItem(3000+int(i),bipolar(routes[i])?"Use unidirectional "+routes[i].title:"Use bidirectional "+routes[i].title);}if(routes.empty())menu.addItem(1,"Drag an LFO, AMP ENV or macro here",false);juce::Component::SafePointer<ModSlider> safe(this);menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(this),[safe,routes,selectedDepth,menuId=id](int action){if(!safe||safe->id!=menuId)return;if(action>=7&&action<=9){for(const auto& a:routes)if(a.depth==selectedDepth){if(action==9)safe->erase(a);else safe->setDepth(a,action==7?0.f:-safe->processor->state.getRawParameterValue(a.depth)->load());break;}return;}if(action==6){safe->showInspector();return;}if(action==3){safe->showTextBox();return;}if(action==4||action==5){safe->keyPressed(juce::KeyPress(action==4?'C':'V',juce::ModifierKeys::commandModifier,0));return;}if(action==2){auto* parameter=safe->processor->state.getParameter(safe->id);safe->setEditedValue(parameter->convertFrom0to1(parameter->getDefaultValue()));return;}if(action>=4000){const int i=action-4000;if(i<int(routes.size()))safe->bypass(routes[size_t(i)]);return;}if(action<100)return;const bool polarity=action>=3000,invert=!polarity&&action>=2000,remove=!polarity&&!invert&&action>=1000;const int i=action-(polarity?3000:invert?2000:remove?1000:100);if(i<0||i>=int(routes.size()))return;const auto a=routes[size_t(i)];safe->select(a);if(polarity)safe->togglePolarity(a);else if(invert){auto* p=safe->processor->state.getParameter(a.depth);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(-p->convertFrom0to1(p->getValue())));p->endChangeGesture();safe->repaint();}else if(remove)safe->erase(a);else safe->showAmount(a.depth,a.title+" -> "+safe->getName());});}
    void modifierKeysChanged(const juce::ModifierKeys& modifiers)override {if(!draggedAmount)PrecisionSlider::modifierKeysChanged(modifiers);}
    void mouseDrag(const juce::MouseEvent& e)override{if(amountCancelled||!isEnabled())return;if(draggedAmount){if(e.getDistanceFromDragStartX()!=0||e.getDistanceFromDragStartY()!=0)polarityClickPending=false;const auto screen=e.eventComponent->localPointToGlobal(e.position);const float value=juce::jlimit(-1.0f,1.0f,amountStart+modulationui::delta(float(amountScreen.y-screen.y),destinationName(),e.mods.isShiftDown(),amountStart));amountStart=value;amountScreen=screen;draggedAmount->setValueNotifyingHost(draggedAmount->convertTo0to1(value));repaint();}else PrecisionSlider::mouseDrag(e);}
    void mouseUp(const juce::MouseEvent& e)override{const bool toggle=polarityClickPending&&!e.mouseWasDraggedSinceMouseDown();polarityClickPending=false;if(amountCancelled){amountCancelled=false;return;}if(draggedAmount){const auto depth=draggedAmount->paramID;e.source.enableUnboundedMouseMovement(false);draggedAmount->endChangeGesture();draggedAmount=nullptr;if(toggle)for(const auto& a:assignments())if(a.depth==depth){togglePolarity(a);break;}repaint();}else PrecisionSlider::mouseUp(e);}
    void mouseDoubleClick(const juce::MouseEvent& e)override{
        if(isEnabled()&&!e.mods.isPopupMenu()){
            const auto routes=assignments();
            if(!routes.empty()&&(e.mods.isAltDown()||modulationui::depthHit(depthAffordance(),e.getEventRelativeTo(this).position))){
                const auto a=active(routes);auto* depth=processor->state.getParameter(a.depth);
                if(draggedAmount==depth){depth->setValueNotifyingHost(depth->convertTo0to1(0.f));amountStart=0.f;}
                else setDepth(a,0.f);
                repaint();return;
            }
        }
        PrecisionSlider::mouseDoubleClick(e);
    }
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)override{if(!isEnabled()||draggedAmount||!std::isfinite(wheel.deltaY))return;const auto routes=assignments();if(processor&&e.mods.isAltDown()&&!routes.empty()){auto* a=processor->state.getParameter(active(routes).depth);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(juce::jlimit(-1.0f,1.0f,a->convertFrom0to1(a->getValue())+modulationui::wheelDepthDelta(wheel,destinationName(),e.mods.isShiftDown(),a->convertFrom0to1(a->getValue())))));a->endChangeGesture();repaint();}else PrecisionSlider::mouseWheelMove(e,wheel);}

    void paint(juce::Graphics& g)override{
        const auto routes=assignments();displayedAmount=nullptr;
        if(!routes.empty()){
            const auto a=active(routes);displayedAmount=processor->state.getParameter(a.depth);displayedTag=modulationui::sourceTag(a.description());
            const float value=displayedAmount->convertFrom0to1(displayedAmount->getValue());
            getProperties().set("modDepth",double(value));getProperties().set("modStart",rangePosition(a,bipolar(a)?-1:0));getProperties().set("modEnd",rangePosition(a));
            auto colour=juce::Colour(infinityui::signalColour);if(value<0)colour=colour.brighter(.25f);getProperties().set("modColour",juce::int64(colour.getARGB()));
        }else{
            getProperties().remove("modDepth");getProperties().remove("modEnd");getProperties().remove("modStart");getProperties().remove("modColour");
        }
        PrecisionSlider::paint(g);
    }
    void mouseEnter(const juce::MouseEvent& e)override{PrecisionSlider::mouseEnter(e);repaint();}
    void mouseExit(const juce::MouseEvent& e)override{PrecisionSlider::mouseExit(e);repaint();}
    void paintOverChildren(juce::Graphics& g)override{
        // Keep the modulation ring as a discoverable indicator, but the large
        // source/percentage box is contextual, not permanent visual clutter.
        if(auto* depth=draggedAmount?draggedAmount:displayedAmount)
            modulationui::paintDepth(g,depthAffordance(),depth->convertFrom0to1(depth->getValue()),displayedTag,instrument::body(10),draggedAmount!=nullptr,isRotary(),isMouseOverOrDragging(true)||hovering||draggedAmount!=nullptr);
        if(hovering)modulationui::paintDropHighlight(g,*this);
    }
    void enablementChanged()override {if(isEnabled())amountCancelled=false;if(!isEnabled()&&draggedAmount){polarityClickPending=false;draggedAmount->endChangeGesture();draggedAmount=nullptr;juce::Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);amountCancelled=true;}PrecisionSlider::enablementChanged();}
    ~ModSlider()override{if(draggedAmount){draggedAmount->endChangeGesture();juce::Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);}popup.reset();amount.reset();}
};
class SpringPitchWheel final:public ModSlider {
    double previousDown=-1,previousUp=-1;
public:
    void setTravel(double down,double up){if(down==previousDown&&up==previousUp)return;previousDown=down;previousUp=up;
        if(down==0&&up==0){setEnabled(false);setValue(0,juce::dontSendNotification);return;}setEnabled(true);
        juce::NormalisableRange<double> range(-down,up,
            [down,up](double,double,double t){return t<.5?(t-.5)*2*down:(t-.5)*2*up;},
            [down,up](double,double,double value){return value<0?(down>0?.5+.5*value/down:.5):(up>0?.5+.5*value/up:.5);},
            [down,up](double,double,double value){return juce::jlimit(-down,up,value);});setNormalisableRange(range);
    }

    void mouseUp(const juce::MouseEvent& e)override{if(!e.mods.isPopupMenu()&&!isModulationAmountGesture())setValue(0,juce::sendNotificationSync);ModSlider::mouseUp(e);}
};
class ModSourceButton:public juce::TextButton {
public:
    juce::String description;
    juce::String getTooltip()override{return "Drag "+getButtonText().replace(" +","")+" onto a supported control. Drag its coloured ring, percentage or lit edge to adjust depth.";}
    void mouseDown(const juce::MouseEvent& e)override{getTopLevelComponent()->getProperties().set("selectedModSource",description);getTopLevelComponent()->repaint();juce::TextButton::mouseDown(e);}
    void mouseDrag(const juce::MouseEvent& e)override{if(e.getDistanceFromDragStart()>5)if(auto* c=juce::DragAndDropContainer::findParentDragContainerFor(this))if(!c->isDragAndDropActive())c->startDragging(description,this);}
};
inline void configureTimeKnob(juce::Slider& slider){
    // Host attachments retain their native ranges. The precision slider uses
    // an individual UI response profile rather than rewriting parameter skew.
    slider.setMouseDragSensitivity(350);
    slider.textFromValueFunction=[](double v){return controlresponse::timeText(v);};
    slider.valueFromTextFunction=[&slider](const juce::String& text){return controlresponse::secondsFromText(text,slider.getValue());};
    slider.setTooltip("Fine timing near zero. Shift-drag is 10x finer; enter ms or seconds; double-click resets.");slider.updateText();
}
