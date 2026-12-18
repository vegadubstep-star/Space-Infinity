#pragma once
// Use the host parameter default, including skewed ranges and discrete choices.
inline void restoreParameter(RangedAudioParameter& p,float value=-1){
 p.beginChangeGesture();p.setValueNotifyingHost(value<0?p.getDefaultValue():value);p.endChangeGesture();
}
inline void resetMenu(Component& owner,std::vector<RangedAudioParameter*> params,String label="Reset to default",float value=-1){
 if(params.empty())return;
 PopupMenu menu;
 if(params.size()==1)label+="  ("+params[0]->getText(value<0?params[0]->getDefaultValue():value,32)+")";
 menu.addItem(1,label);
 Component::SafePointer<Component> safe(&owner);
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&owner),[safe,params,value](int result){
  if(safe&&result==1)for(auto* p:params)restoreParameter(*p,value);
 });
}
struct ResetBinding{virtual ~ResetBinding()=default;RangedAudioParameter* parameter=nullptr;float resetValue=-1;std::function<void()> customReset;};
struct EmbeddedModulationHost {
 virtual ~EmbeddedModulationHost()=default;
 virtual bool acceptsModulation(RangedAudioParameter&)=0;
 virtual bool dropModulation(const String&,RangedAudioParameter&,Component&)=0;
 virtual void inspectModulation(RangedAudioParameter&,Component&)=0;
 virtual void removeModulation(RangedAudioParameter&,RangedAudioParameter&)=0;
 virtual void toggleModulationPolarity(RangedAudioParameter&,RangedAudioParameter&) {}
 virtual RangedAudioParameter* activeModulationAmount(RangedAudioParameter&)=0;
 virtual void selectModulationTarget(RangedAudioParameter&)=0;
};
template<class Base>struct ResetControl:Base,ResetBinding,DragAndDropTarget{
 using Base::Base;
 bool popup=false,modulationHover=false,modulationCancelled=false,polarityClickPending=false;
 RangedAudioParameter* modulationDrag=nullptr;float modulationStart=0,modulationOriginal=0;juce::Point<float> modulationScreen;
 EmbeddedModulationHost* modulationHost()const{for(auto* c=this->getParentComponent();c;c=c->getParentComponent())if(auto* host=dynamic_cast<EmbeddedModulationHost*>(c))return host;return nullptr;}
 bool isInterestedInDragSource(const DragAndDropTarget::SourceDetails& d)override{auto* host=modulationHost();return this->isEnabled()&&parameter&&host&&d.description.toString().startsWith("INFINITY:")&&host->acceptsModulation(*parameter);}
 void itemDragEnter(const DragAndDropTarget::SourceDetails&)override{modulationHover=true;this->repaint();}
 void itemDragExit(const DragAndDropTarget::SourceDetails&)override{modulationHover=false;this->repaint();}
 void itemDropped(const DragAndDropTarget::SourceDetails& d)override{
  modulationHover=false;if(isInterestedInDragSource(d))if(auto* host=modulationHost())if(parameter)host->dropModulation(d.description.toString(),*parameter,*this);this->repaint();
 }
 Rectangle<int> depthBadgeBounds()const{
  if constexpr(std::is_base_of_v<Slider,Base>){
   auto b=this->getLocalBounds().reduced(2);
   if(b.getWidth()>=28&&b.getHeight()>=24){auto top=b.removeFromTop(14);return top.removeFromRight(jmin(64,top.getWidth()));}
  }
  return {};
 }
 bool depthHit(Point<float> pos){
  if constexpr(std::is_base_of_v<Slider,Base>){
#if INFINITY_EMBEDDED_SUITE
   return ::modulationui::depthHit(::modulationui::affordance(*this),pos);
#else
   if(depthBadgeBounds().contains(pos.roundToInt()))return true;
   const auto b=this->getLookAndFeel().getSliderLayout(*this).sliderBounds.toFloat();
   if(this->isRotary()){
    const float radius=jmin(b.getWidth(),b.getHeight())*.43f;
    return radius>=8.f&&std::abs(pos.getDistanceFrom(b.getCentre())-radius)<=4.f;
   }
   // Tiny horizontal controls cannot fit a badge: their lit top edge is
   // still directly draggable, without stealing the numeric text box.
   return depthBadgeBounds().isEmpty()&&b.contains(pos)&&pos.y<b.getY()+4.f;
#endif
  }
  return false;
 }
 static String depthTag(const RangedAudioParameter& depth){
  const auto tag=[](const String& id,const char* prefix,const char* label){
   return String(label)+String(id.substring(int(String(prefix).length())).getIntValue()+1);
  };
  const auto& id=depth.paramID;
  if(id.startsWith("lfoFlexDepth"))return tag(id,"lfoFlexDepth","L");
  if(id.startsWith("freeMacroDepth"))return tag(id,"freeMacroDepth","M");
  if(id.startsWith("performanceFlexDepth"))return tag(id,"performanceFlexDepth","P");
  if(id.startsWith("ampFlexDepth"))return "ENV";
  return {};
 }
 void mouseEnter(const MouseEvent& e)override{Base::mouseEnter(e);this->repaint();}
 void mouseExit(const MouseEvent& e)override{Base::mouseExit(e);this->repaint();}
 void paintOverChildren(Graphics& g)override{
  if constexpr(std::is_base_of_v<Slider,Base>){
   if(parameter)if(auto* host=modulationHost())if(auto* depth=modulationDrag?modulationDrag:host->activeModulationAmount(*parameter)){
#if INFINITY_EMBEDDED_SUITE
    ::modulationui::paintDepth(g,::modulationui::affordance(*this),depth->convertFrom0to1(depth->getValue()),::modulationui::depthTag(depth->paramID),Hardware::type(10,0,false),modulationDrag!=nullptr,false,this->isMouseOverOrDragging(true)||modulationHover||modulationDrag!=nullptr);
#else
    const auto ink=Colour(0xff76ceff);const float value=depth->convertFrom0to1(depth->getValue());
    auto b=this->getLookAndFeel().getSliderLayout(*this).sliderBounds.toFloat();
    g.setColour(ink.withAlpha(value==0.f?.4f:.95f));
    if(this->isRotary()){
     const float radius=jmin(b.getWidth(),b.getHeight())*.43f;
     if(radius>=8.f)g.drawEllipse(b.getCentreX()-radius,b.getCentreY()-radius,radius*2,radius*2,1.7f);
    }else g.drawRoundedRectangle(b.reduced(1.f),2.f,1.3f);
    const auto badge=depthBadgeBounds();
    if(!badge.isEmpty()){
     g.setColour(Colour(0xf5101920));g.fillRoundedRectangle(badge.toFloat(),3.f);
     g.setColour(ink);g.drawRoundedRectangle(badge.toFloat().reduced(.5f),3.f,.8f);
     const auto amount=String(value>0?"+":"")+String(value*100.f,modulationDrag?1:0)+"%";
     g.setFont(Hardware::type(10,0,false));g.drawFittedText((badge.getWidth()>=48?depthTag(*depth)+" ":String{})+amount,badge.reduced(2,0),Justification::centred,1,.72f);
    }
#endif
   }
  }
  if(modulationHover){
#if INFINITY_EMBEDDED_SUITE
   ::modulationui::paintDropHighlight(g,*this);
#else
   g.setColour(Colour(0xff76ceff));g.drawRoundedRectangle(this->getLocalBounds().toFloat().reduced(1.f),4.f,2.f);
#endif
  }
 }

 void mouseDown(const MouseEvent& e)override{
  if(!this->isEnabled())return;modulationCancelled=false;polarityClickPending=false;
  if(parameter)if(auto* host=modulationHost())if(host->acceptsModulation(*parameter)){
   host->selectModulationTarget(*parameter);
   auto* depth=host->activeModulationAmount(*parameter);
   if(depth&&!e.mods.isPopupMenu()&&(e.mods.isAltDown()||depthHit(e.getEventRelativeTo(this).position))){
    popup=false;modulationDrag=depth;polarityClickPending=e.mods.isShiftDown()&&e.mods.isAltDown();modulationOriginal=modulationStart=depth->convertFrom0to1(depth->getValue());
    modulationScreen=e.eventComponent->localPointToGlobal(e.position);depth->beginChangeGesture();e.source.enableUnboundedMouseMovement(true,false);this->repaint();return;
   }
   if(e.mods.isPopupMenu()){
    popup=true;PopupMenu menu;menu.addItem(1,"Modulation inspector...");menu.addItem(2,"Reset control");
    if(depth){menu.addItem(3,"Zero selected modulation");menu.addItem(5,"Invert selected modulation");menu.addItem(4,"Remove selected modulation");}
    Component::SafePointer<ResetControl<Base>> self(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[self,depth](int choice){
     if(!self||!self->parameter)return;
     if(choice==1){if(auto* h=self->modulationHost())h->inspectModulation(*self->parameter,*self);}
     else if(choice==2){if(self->customReset)self->customReset();else restoreParameter(*self->parameter,self->resetValue);}
     else if(choice==3&&depth){restoreParameter(*depth,depth->convertTo0to1(0.f));self->repaint();}
     else if(choice==5&&depth){restoreParameter(*depth,depth->convertTo0to1(-depth->convertFrom0to1(depth->getValue())));self->repaint();}
     else if(choice==4&&depth){if(auto* h=self->modulationHost())h->removeModulation(*self->parameter,*depth);self->repaint();}
    });return;
   }
  }
  popup=parameter&&e.mods.isPopupMenu();
  if(popup&&customReset){
   PopupMenu menu;menu.addItem(1,"Reset to default");
   Component::SafePointer<ResetControl<Base>> self(this);
   menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[self](int result){if(self&&result==1)self->customReset();});
  }else if(popup)resetMenu(*this,{parameter},"Reset to default",resetValue);else Base::mouseDown(e);
 }
 bool keyPressed(const KeyPress& key)override{
  if(modulationDrag&&key.getKeyCode()==KeyPress::escapeKey){
   modulationDrag->setValueNotifyingHost(modulationDrag->convertTo0to1(modulationOriginal));modulationDrag->endChangeGesture();modulationDrag=nullptr;
   Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);modulationCancelled=true;polarityClickPending=false;this->repaint();return true;
  }
  return modulationDrag?false:Base::keyPressed(key);
 }
 void modifierKeysChanged(const ModifierKeys& modifiers)override{if(!modulationDrag)Base::modifierKeysChanged(modifiers);}
 void mouseDrag(const MouseEvent& e)override{
  if(!this->isEnabled()||modulationCancelled)return;
  if(modulationDrag){
   if(e.getDistanceFromDragStartX()!=0||e.getDistanceFromDragStartY()!=0)polarityClickPending=false;
   const auto screen=e.eventComponent->localPointToGlobal(e.position);
   const float pixels=float(modulationScreen.y-screen.y);
   const auto name=parameter?parameter->getName(160):String{};
#if INFINITY_EMBEDDED_SUITE
   const float change=::modulationui::delta(pixels,name,e.mods.isShiftDown(),modulationStart);
#else
   const bool frequency=name.containsIgnoreCase("freq")||name.containsIgnoreCase("cutoff")||name.endsWithIgnoreCase("Hz");
   const float change=pixels/(frequency?1600.f:500.f)*(e.mods.isShiftDown()?.1f:1.f);
#endif
   const float value=jlimit(-1.f,1.f,modulationStart+change);modulationStart=value;modulationScreen=screen;
   modulationDrag->setValueNotifyingHost(modulationDrag->convertTo0to1(value));this->repaint();
  }else if(!popup)Base::mouseDrag(e);
 }
 void mouseUp(const MouseEvent& e)override{
  const bool toggle=polarityClickPending&&!e.mouseWasDraggedSinceMouseDown();polarityClickPending=false;
  if(modulationCancelled){modulationCancelled=false;popup=false;return;}
  if(modulationDrag){auto* depth=modulationDrag;e.source.enableUnboundedMouseMovement(false);depth->endChangeGesture();modulationDrag=nullptr;if(toggle&&parameter)if(auto* host=modulationHost())host->toggleModulationPolarity(*parameter,*depth);this->repaint();}
  else if(!popup)Base::mouseUp(e);popup=false;
 }
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
  if(modulationDrag||popup||!this->isEnabled())return;
#if INFINITY_EMBEDDED_SUITE
  if(parameter&&e.mods.isAltDown())if(auto* host=modulationHost())if(auto* depth=host->activeModulationAmount(*parameter)){
   const float raw=depth->convertFrom0to1(depth->getValue());const float change=::modulationui::wheelDepthDelta(wheel,parameter->getName(160),e.mods.isShiftDown(),raw);
   restoreParameter(*depth,depth->convertTo0to1(jlimit(-1.f,1.f,raw+change)));this->repaint();return;
  }
#endif
  Base::mouseWheelMove(e,wheel);
 }
 void enablementChanged()override{if(!this->isEnabled()&&modulationDrag){modulationDrag->endChangeGesture();modulationDrag=nullptr;modulationCancelled=true;polarityClickPending=false;Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);}Base::enablementChanged();}
 ~ResetControl()override{if(modulationDrag){modulationDrag->endChangeGesture();Desktop::getInstance().getMainMouseSource().enableUnboundedMouseMovement(false);}}
 void mouseDoubleClick(const MouseEvent& e)override{if(this->isEnabled()&&!e.mods.isPopupMenu()){
  if(parameter&&(e.mods.isAltDown()||depthHit(e.getEventRelativeTo(this).position)))if(auto* host=modulationHost())if(auto* depth=host->activeModulationAmount(*parameter)){
   if(modulationDrag==depth){depth->setValueNotifyingHost(depth->convertTo0to1(0.f));modulationStart=0.f;}else restoreParameter(*depth,depth->convertTo0to1(0.f));
   this->repaint();return;
  }
#if INFINITY_EMBEDDED_SUITE
 if constexpr(std::is_base_of_v<Slider,Base>){if(parameter){if(customReset)customReset();else restoreParameter(*parameter,resetValue);return;}}
#endif
 Base::mouseDoubleClick(e);}}
};
#if INFINITY_EMBEDDED_SUITE
using ResetSlider=ResetControl<::PrecisionSlider>;
#else
using ResetSlider=ResetControl<Slider>;
#endif
using ResetChoice=ResetControl<ComboBox>;
using ResetButton=ResetControl<TextButton>;
template<class Attachment>struct Bound:Attachment{
 template<class C>Bound(Tree& tree,const String& id,C& c):Attachment(tree,id,c){
  if(auto* b=dynamic_cast<ResetBinding*>(&c))b->parameter=tree.getParameter(id);
  c.getProperties().set("spaceStackParameterId",id);
#if INFINITY_EMBEDDED_SUITE
  if(auto* slider=dynamic_cast<::PrecisionSlider*>(&c))if(auto* parameter=tree.getParameter(id)){
   const auto display=slider->getTextFromValue((slider->getMinimum()+slider->getMaximum())*.5);
   const auto unit=display.containsIgnoreCase("hz")?" Hz":display.containsIgnoreCase("ms")?" ms":display.trim().endsWithChar('s')?" s":"";
   slider->setControlProfile(id,parameter->getName(120)+unit);
  }
#endif
 }
};

