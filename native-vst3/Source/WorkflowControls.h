#pragma once
#include "PluginProcessor.h"
#include "PopupScope.h"
#include "ControlGeometry.h"
#include "VisualStyle.h"
#include "ControlHelp.h"
#include "ModulationInspector.h"
class ModSlider:public juce::Slider,public juce::DragAndDropTarget {
    struct Assignment {juce::String title,depth;int source,slot;bool legacy;
        juce::String description()const{return legacy?(source==7?juce::String("INFINITY:ENV:0"):source<4?"INFINITY:PERFORMANCE:"+juce::String(source):"INFINITY:LFO:"+juce::String(source-4)):(source==9?juce::String("INFINITY:ENV:0"):source<3?"INFINITY:MACRO:"+juce::String(source):source<6?"INFINITY:LFO:"+juce::String(source-3):"INFINITY:PERFORMANCE:"+juce::String(source-6));}
    };
    struct Amount:public juce::Component {
        juce::Label title;juce::Slider slider;juce::TextButton zero{"ZERO"},remove{"REMOVE"};
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> binding;
        Amount(SpaceInfinityProcessor& p,const juce::String& id,const juce::String& caption,std::function<void()> erase){setSize(310,130);title.setText(caption,juce::dontSendNotification);title.setBounds(10,5,290,28);slider.setBounds(10,38,290,38);slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,76,25);slider.setSliderStyle(juce::Slider::LinearHorizontal);binding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,slider);slider.setName("Modulation amount");slider.setMouseDragSensitivity(350);slider.textFromValueFunction=[](double v){return (v>0?"+":"")+juce::String(v*100,1)+" %";};slider.valueFromTextFunction=[](const juce::String& s){return s.getDoubleValue()/100;};slider.updateText();zero.setBounds(10,89,90,27);remove.setBounds(190,89,110,27);zero.onClick=[this]{slider.setValue(0,juce::sendNotificationSync);};remove.onClick=std::move(erase);addAndMakeVisible(title);addAndMakeVisible(slider);addAndMakeVisible(zero);addAndMakeVisible(remove);}
    };
    SpaceInfinityProcessor* processor=nullptr;juce::String id;int target=-1;bool hovering=false;juce::RangedAudioParameter* draggedAmount=nullptr;float amountStart=0;bool polarityClick=false;int normalSensitivity=0;
    std::unique_ptr<juce::Component> amount;std::unique_ptr<juce::CallOutBox> popup;
    std::vector<Assignment> assignments()const{
        std::vector<Assignment> result;if(!processor||target<0)return result;
        for(int s=0;s<10;++s)for(int slot=0;slot<16;++slot)if(processor->flexibleSourceTarget(s,slot)==target)result.push_back({s==9?juce::String("Amp envelope"):s>=6?processor->macroNames()[s-6]:s<3?processor->state.state.getProperty("macroLabel"+juce::String(s),"Macro "+juce::String(s+4)).toString():"LFO "+juce::String(s-2),processor->flexibleDepthId(s,slot),s,slot,false});
        const int legacy=processor->legacyTargetIndex(id);if(legacy>0)for(int s=0;s<8;++s)for(int slot=0;slot<3;++slot)if(int(processor->state.getRawParameterValue(processor->modulationRouteId(s,slot,false))->load())==legacy){const auto name=s<4?processor->macroNames()[s]:s==7?juce::String("Amp envelope"):"LFO "+juce::String(s-3);result.push_back({name,processor->modulationRouteId(s,slot,true),s,slot,true});}return result;
    }
    Assignment active(const std::vector<Assignment>& routes)const{const auto selected=getTopLevelComponent()->getProperties()["selectedModSource"].toString();for(const auto& a:routes)if(a.description()==selected)return a;const auto depth=getProperties()["selectedModDepth"].toString();for(const auto& a:routes)if(a.depth==depth)return a;return routes.front();}
    bool bipolar(const Assignment& a)const{const auto key=SpaceInfinityProcessor::modulationPolarityId(a.source,a.slot,a.legacy);if(key.isEmpty())return false;const int mode=int(processor->state.getRawParameterValue(key)->load());return a.legacy?(mode==2||(mode==0&&a.source<7&&processor->legacyTargetIndex(id)==25)):mode!=0;}
    void togglePolarity(const Assignment& a){const auto key=SpaceInfinityProcessor::modulationPolarityId(a.source,a.slot,a.legacy);if(key.isEmpty())return;auto* p=processor->state.getParameter(key);const float next=bipolar(a)?(a.legacy?1.0f:0.0f):(a.legacy?2.0f:1.0f);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(next));p->endChangeGesture();repaint();}
    double rangePosition(const Assignment& a,float sourceValue=1){auto* parameter=processor->state.getParameter(id);const float depth=processor->state.getRawParameterValue(a.depth)->load()*sourceValue;const float base=float(getValue());float value=base;
        if(!a.legacy)value=parameter->convertFrom0to1(juce::jlimit(0.0f,1.0f,parameter->convertTo0to1(base)+depth));
        else {const int t=processor->legacyTargetIndex(id);if(t==1||t==9||t==15||t==18||t==21||t==22)value=base*std::exp2(depth*2);else if(t==4)value=base*std::exp2(depth*3);else value=base+depth*(t==2?.02f:t==3||t==6||t==7||t==8||t==10?.4f:t==5?.45f:t==23||t==24?1:t==25?4:.5f);}
        return valueToProportionOfLength(juce::jlimit(float(getMinimum()),float(getMaximum()),value));}
    void select(const Assignment& a){getProperties().set("selectedModDepth",a.depth);getTopLevelComponent()->getProperties().set("selectedModSource",a.description());getTopLevelComponent()->repaint();}
    juce::String amountText(const Assignment& a)const{const float value=processor->state.getRawParameterValue(a.depth)->load();return (value>0?"+":"")+juce::String(value*100,1)+"%";}
    void erase(const Assignment& a){if(a.legacy){auto* parameter=processor->state.getParameter(processor->modulationRouteId(a.source,a.slot,false));parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(0));parameter->endChangeGesture();}else processor->assignFlexibleSource(a.source,a.slot,-1);if(popup)popup->dismiss();repaint();}
    double travelExponent()const{
        if(!isRotary())return 1;
        if(id=="res")return 1.6;
        if(id=="filterInputDrive"||id=="drive")return 2;
        if(id=="osc1Detune"||id=="osc2Detune")return 1.7;
        return 1;
    }
    bool frequencyTravel()const{return isRotary()&&getMinimum()>0&&(id=="cutoff"||id.endsWith("Freq")||id.endsWith("Frequency")||id.endsWith("Tone")||id.endsWith("Rate"));}
    void bypass(const Assignment& a){const auto key="bypassed_"+a.depth;auto* parameter=processor->state.getParameter(a.depth);const float current=processor->state.getRawParameterValue(a.depth)->load();float next=0;if(current!=0)processor->state.state.setProperty(key,current,nullptr);else {next=float(processor->state.state.getProperty(key,.25f));processor->state.state.removeProperty(key,nullptr);}parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(next));parameter->endChangeGesture();repaint();}
public:
    void setEditedValue(double value){juce::Slider::ScopedDragNotification gesture(*this);setValue(value,juce::sendNotificationSync);}
    ModSlider(){
        setWantsKeyboardFocus(true);
        setScrollWheelEnabled(false); // Wheel scrolls a rack; Alt-wheel explicitly edits.
        setMouseDragSensitivity(350);
        setPopupDisplayEnabled(true,false,nullptr);
    }
    bool keyPressed(const juce::KeyPress& key)override{
        if(!isEnabled())return false;
        const int code=key.getKeyCode();
        if(key.getModifiers().isCommandDown()){
            if(code=='C'){juce::SystemClipboard::copyTextToClipboard(getTextFromValue(getValue()));return true;}
            if(code=='V'){
                const auto text=juce::SystemClipboard::getTextFromClipboard().trim();
                if(text.containsAnyOf("0123456789")||text.equalsIgnoreCase("C")){const double value=getValueFromText(text);if(std::isfinite(value))setEditedValue(juce::jlimit(getMinimum(),getMaximum(),value));}
                return true;
            }
        }
        if(code==juce::KeyPress::returnKey){showTextBox();return true;}
        if(code==juce::KeyPress::backspaceKey||code==juce::KeyPress::deleteKey){
            if(processor){auto* a=processor->state.getParameter(id);setEditedValue(a->convertFrom0to1(a->getDefaultValue()));return true;}
        }
        if(code==juce::KeyPress::leftKey||code==juce::KeyPress::downKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::upKey||code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey||code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey){
            const bool negative=code==juce::KeyPress::leftKey||code==juce::KeyPress::downKey||code==juce::KeyPress::pageDownKey;
            double next=valueToProportionOfLength(getValue());
            if(code==juce::KeyPress::homeKey)next=0;else if(code==juce::KeyPress::endKey)next=1;
            else {const double step=(code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey)?.1:key.getModifiers().isShiftDown()?.001:.01;next=juce::jlimit(0.,1.,next+(negative?-step:step));}
            double value=proportionOfLengthToValue(next);
            // Discrete controls must move at least one step on every arrow.
            if(getInterval()>0&&std::abs(value-getValue())<getInterval()*.5&&code!=juce::KeyPress::homeKey&&code!=juce::KeyPress::endKey)value=getValue()+(negative?-getInterval():getInterval());
            setEditedValue(juce::jlimit(getMinimum(),getMaximum(),value));return true;
        }
        return juce::Slider::keyPressed(key);
    }
    double valueToProportionOfLength(double v)override{const double low=getMinimum(),high=getMaximum();if(high<=low)return 0;if(frequencyTravel())return juce::jlimit(0.,1.,std::log(juce::jlimit(low,high,v)/low)/std::log(high/low));const auto exponent=travelExponent();if(exponent!=1)return std::pow(juce::jlimit(0.,1.,(v-low)/(high-low)),1/exponent);return juce::Slider::valueToProportionOfLength(v);}
    double proportionOfLengthToValue(double t)override{t=juce::jlimit(0.,1.,t);const double low=getMinimum(),high=getMaximum();if(frequencyTravel())return low*std::pow(high/low,t);const auto exponent=travelExponent();if(exponent!=1)return low+(high-low)*std::pow(t,exponent);return juce::Slider::proportionOfLengthToValue(t);}
    void initialiseModulation(SpaceInfinityProcessor& p,const juce::String& parameter){processor=&p;id=parameter;target=p.flexibleTargetIndex(id);if(getName().isEmpty())if(auto* a=p.state.getParameter(id))setName(a->getName(80));setTitle(getName());setDescription("Adjust "+getName()+". Enter types a value; Shift and arrows give fine adjustment.");if(auto* a=p.state.getParameter(id))setDoubleClickReturnValue(true,a->convertFrom0to1(a->getDefaultValue()));getProperties().set("modParam",id);getProperties().set("hardwarePrimary",id=="cutoff"||id=="distDrive");}
    bool isInterestedInDragSource(const SourceDetails& s)override{const auto d=s.description.toString();return processor&&target>=0&&(d.startsWith("INFINITY:LFO:")||d.startsWith("INFINITY:MACRO:")||d.startsWith("INFINITY:PERFORMANCE:")||d=="INFINITY:ENV:0");}
    void itemDragEnter(const SourceDetails&)override{hovering=true;repaint();}
    void itemDragExit(const SourceDetails&)override{hovering=false;repaint();}
    void itemDropped(const SourceDetails& s)override{hovering=false;if(processor&&processor->dropModulation(s.description.toString(),id)){const auto depth=processor->modulationDepthFor(s.description.toString(),id);for(const auto& a:assignments())if(a.depth==depth){select(a);break;}}repaint();}
    juce::String getTooltip()override{auto text=controlhelp::forParameter(id);const auto custom=juce::Slider::getTooltip();if(custom.isNotEmpty())text+=(text.isEmpty()?"":"\n")+custom;if(text.isEmpty())text=getName();text+="\nEnter: type value · Shift-drag: fine · double-click: reset · Alt-wheel: edit.";const auto routes=assignments();if(routes.empty())return text;const auto a=active(routes);return text+"\n"+a.title+": "+amountText(a)+". Drag the small halo, outer ring or Alt-drag the knob; Shift = fine; Shift+Alt-click = direction; right-click = type / invert / remove.";}
    void closeAmountPopup(juce::Component* keep=nullptr){if(keep&&(keep==this||(popup&&popup->isParentOf(keep))))return;popup.reset();amount.reset();}
    void showInspector(){if(!processor||id.isEmpty())return;if(auto* host=popupHostFor(this))host->dismissPopupsFor(this);popup.reset();amount.reset();amount=std::make_unique<ModulationInspector>(*processor,id);juce::Component* parent=getParentComponent();while(parent&&!dynamic_cast<PopupHost*>(parent))parent=parent->getParentComponent();popup=std::make_unique<juce::CallOutBox>(*amount,parent?parent->getLocalArea(this,getLocalBounds()):getScreenBounds(),parent);popup->enterModalState(true,nullptr,false);}
    void showAmount(const juce::String& depth,const juce::String& caption){if(!processor||depth.isEmpty())return;if(auto* host=popupHostFor(this))host->dismissPopupsFor(this);for(const auto& a:assignments())if(a.depth==depth){select(a);break;}popup.reset();amount.reset();juce::Component::SafePointer<ModSlider> safe(this);amount=std::make_unique<Amount>(*processor,depth,caption,[safe,depth]{if(safe)for(const auto& a:safe->assignments())if(a.depth==depth){safe->erase(a);break;}});juce::Component* parent=getParentComponent();while(parent&&!dynamic_cast<PopupHost*>(parent))parent=parent->getParentComponent();const auto anchor=parent?parent->getLocalArea(this,getLocalBounds()):getScreenBounds();popup=std::make_unique<juce::CallOutBox>(*amount,anchor,parent);popup->setLookAndFeel(&getLookAndFeel());popup->enterModalState(true,nullptr,false);}
    void mouseDown(const juce::MouseEvent& e)override{if(processor)getTopLevelComponent()->getProperties().set("inspectedParameter",id);if(processor&&isRotary()&&!e.mods.isPopupMenu()){const auto routes=assignments();auto bounds=getLocalBounds().toFloat();if(getTextBoxPosition()==juce::Slider::TextBoxBelow)bounds.removeFromBottom(float(getTextBoxHeight()));const float radius=instrument::knobRadius(*this,bounds.getWidth(),bounds.getHeight())*1.13f;if(!routes.empty()&&(e.mods.isAltDown()||std::abs(e.position.getDistanceFrom(bounds.getCentre())-radius)<4||e.position.getDistanceFrom(bounds.getCentre().getPointOnCircumference(radius,-juce::MathConstants<float>::pi*.25f))<6)){const auto a=active(routes);select(a);draggedAmount=processor->state.getParameter(a.depth);amountStart=draggedAmount->convertFrom0to1(draggedAmount->getValue());polarityClick=e.mods.isAltDown()&&e.mods.isShiftDown();draggedAmount->beginChangeGesture();return;}}
        if(!processor||!e.mods.isPopupMenu()){if(e.mods.isShiftDown()){normalSensitivity=getMouseDragSensitivity();setMouseDragSensitivity(normalSensitivity*10);}juce::Slider::mouseDown(e);return;}const auto routes=assignments();juce::PopupMenu menu;menu.addItem(2,"Reset control");menu.addItem(3,"Type value...");menu.addItem(4,"Copy value");menu.addItem(5,"Paste value");menu.addItem(6,"Modulation inspector...");menu.addSeparator();for(size_t i=0;i<routes.size();++i){menu.addItem(100+int(i),routes[i].title+" amount...");menu.addItem(2000+int(i),"Invert "+routes[i].title+" amount");menu.addItem(1000+int(i),"Remove "+routes[i].title);menu.addItem(4000+int(i),(processor->state.getRawParameterValue(routes[i].depth)->load()==0?"Enable ":"Bypass ")+routes[i].title);if(SpaceInfinityProcessor::modulationPolarityId(routes[i].source,routes[i].slot,routes[i].legacy).isNotEmpty())menu.addItem(3000+int(i),bipolar(routes[i])?"Use unidirectional "+routes[i].title:"Use bidirectional "+routes[i].title);}if(routes.empty())menu.addItem(1,"Drag an LFO, AMP ENV or macro here",false);juce::Component::SafePointer<ModSlider> safe(this);menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(this),[safe,routes](int action){if(!safe)return;if(action==6){safe->showInspector();return;}if(action==3){safe->showTextBox();return;}if(action==4||action==5){safe->keyPressed(juce::KeyPress(action==4?'C':'V',juce::ModifierKeys::commandModifier,0));return;}if(action==2){auto* parameter=safe->processor->state.getParameter(safe->id);safe->setEditedValue(parameter->convertFrom0to1(parameter->getDefaultValue()));return;}if(action>=4000){const int i=action-4000;if(i<int(routes.size()))safe->bypass(routes[size_t(i)]);return;}if(action<100)return;const bool polarity=action>=3000,invert=!polarity&&action>=2000,remove=!polarity&&!invert&&action>=1000;const int i=action-(polarity?3000:invert?2000:remove?1000:100);if(i<0||i>=int(routes.size()))return;const auto a=routes[size_t(i)];safe->select(a);if(polarity)safe->togglePolarity(a);else if(invert){auto* p=safe->processor->state.getParameter(a.depth);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(-p->convertFrom0to1(p->getValue())));p->endChangeGesture();safe->repaint();}else if(remove)safe->erase(a);else safe->showAmount(a.depth,a.title+" -> "+safe->getName());});}
    void mouseDrag(const juce::MouseEvent& e)override{if(draggedAmount){if(e.getDistanceFromDragStart()>3)polarityClick=false;const float value=juce::jlimit(-1.0f,1.0f,amountStart-float(e.getDistanceFromDragStartY())/(e.mods.isShiftDown()?1600:160));draggedAmount->setValueNotifyingHost(draggedAmount->convertTo0to1(value));repaint();}else juce::Slider::mouseDrag(e);}
    void mouseUp(const juce::MouseEvent& e)override{if(draggedAmount){draggedAmount->endChangeGesture();draggedAmount=nullptr;if(polarityClick){const auto routes=assignments();if(!routes.empty())togglePolarity(active(routes));}polarityClick=false;repaint();}else juce::Slider::mouseUp(e);if(normalSensitivity>0){setMouseDragSensitivity(normalSensitivity);normalSensitivity=0;}}
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)override{const auto routes=assignments();if(processor&&e.mods.isAltDown()&&!routes.empty()){auto* a=processor->state.getParameter(active(routes).depth);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(juce::jlimit(-1.0f,1.0f,a->convertFrom0to1(a->getValue())+wheel.deltaY*(e.mods.isShiftDown()?.02f:.2f))));a->endChangeGesture();repaint();}else if(e.mods.isAltDown()){auto fine=wheel;if(e.mods.isShiftDown()){fine.deltaX*=.1f;fine.deltaY*=.1f;}setScrollWheelEnabled(true);juce::Slider::mouseWheelMove(e,fine);setScrollWheelEnabled(false);}else juce::Component::mouseWheelMove(e,wheel);}
    void paint(juce::Graphics& g)override{const auto routes=assignments();if(!routes.empty()){const auto a=active(routes);getProperties().set("modDepth",double(processor->state.getRawParameterValue(a.depth)->load()));getProperties().set("modStart",rangePosition(a,bipolar(a)?-1:0));getProperties().set("modEnd",rangePosition(a));const auto description=a.description();auto colour=juce::Colour(infinityui::signalColour);if(processor->state.getRawParameterValue(a.depth)->load()<0)colour=colour.brighter(.25f);getProperties().set("modColour",juce::int64(colour.getARGB()));}else {getProperties().remove("modDepth");getProperties().remove("modEnd");getProperties().remove("modStart");}juce::Slider::paint(g);if(!routes.empty()&&!isRotary()){g.setColour(juce::Colour(0xff76ceff));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),3,.8f);}if(hovering){g.setColour(juce::Colour(0xff76ceff));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),4,2);}if(draggedAmount){const float v=draggedAmount->convertFrom0to1(draggedAmount->getValue());const auto label=juce::Rectangle<float>(0,0,float(getWidth()),14);g.setColour(juce::Colour(0xf50e0f10));g.fillRoundedRectangle(label,2);g.setColour(juce::Colour(0xffa7d0e7));g.setFont(instrument::body(10));g.drawText((v>0?"+":"")+juce::String(v*100,1)+"%",label,juce::Justification::centred);}}
    ~ModSlider()override{if(draggedAmount)draggedAmount->endChangeGesture();popup.reset();amount.reset();}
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

    void mouseUp(const juce::MouseEvent& e)override{if(!e.mods.isPopupMenu())setValue(0,juce::sendNotificationSync);ModSlider::mouseUp(e);}
};
class ModSourceButton:public juce::TextButton {
public:
    juce::String description;
    void mouseDown(const juce::MouseEvent& e)override{getTopLevelComponent()->getProperties().set("selectedModSource",description);getTopLevelComponent()->repaint();juce::TextButton::mouseDown(e);}
    void mouseDrag(const juce::MouseEvent& e)override{if(e.getDistanceFromDragStart()>5)if(auto* c=juce::DragAndDropContainer::findParentDragContainerFor(this))if(!c->isDragAndDropActive())c->startDragging(description,this);}
};
inline void configureTimeKnob(juce::Slider& slider){auto range=juce::NormalisableRange<double>(slider.getMinimum(),slider.getMaximum(),.00001);range.setSkewForCentre(juce::jlimit(range.start+.00001,range.end-.00001,.025));slider.setNormalisableRange(range);slider.setMouseDragSensitivity(350);slider.textFromValueFunction=[](double v){return v<.1?juce::String(v*1000,2)+" ms":juce::String(v,3)+" s";};slider.valueFromTextFunction=[](const juce::String& s){return s.getDoubleValue()/(s.containsIgnoreCase("ms")?1000:1);};slider.setTooltip("Fine timing near zero. Shift-drag for precision; type ms or seconds; double-click resets.");slider.updateText();}
