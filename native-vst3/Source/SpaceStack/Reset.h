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
 virtual RangedAudioParameter* activeModulationAmount(RangedAudioParameter&)=0;
 virtual void selectModulationTarget(RangedAudioParameter&)=0;
};
template<class Base>struct ResetControl:Base,ResetBinding,DragAndDropTarget{
 using Base::Base;
 bool popup=false;RangedAudioParameter* modulationDrag=nullptr;float modulationStart=0;
 EmbeddedModulationHost* modulationHost()const{for(auto* c=this->getParentComponent();c;c=c->getParentComponent())if(auto* host=dynamic_cast<EmbeddedModulationHost*>(c))return host;return nullptr;}
 bool isInterestedInDragSource(const DragAndDropTarget::SourceDetails& d)override{auto* host=modulationHost();return parameter&&host&&d.description.toString().startsWith("INFINITY:")&&host->acceptsModulation(*parameter);}
 void itemDropped(const DragAndDropTarget::SourceDetails& d)override{if(auto* host=modulationHost())if(parameter)host->dropModulation(d.description.toString(),*parameter,*this);}
 void paintOverChildren(Graphics& g)override{if constexpr(std::is_base_of_v<Slider,Base>){if(parameter)if(auto* host=modulationHost())if(auto* depth=host->activeModulationAmount(*parameter)){auto b=this->getLocalBounds().toFloat();if(this->getTextBoxPosition()==Slider::TextBoxBelow)b.removeFromBottom(float(this->getTextBoxHeight()));const float radius=juce::jmin(b.getWidth(),b.getHeight())*.43f;g.setColour(Colour(0xff76ceff).withAlpha(depth->getValue()==.5f?.35f:.9f));g.drawEllipse(b.getCentreX()-radius,b.getCentreY()-radius,radius*2,radius*2,1.2f);}}}

 void mouseDown(const MouseEvent& e)override{
  if(parameter)if(auto* host=modulationHost())if(host->acceptsModulation(*parameter)){
   host->selectModulationTarget(*parameter);
   if(e.mods.isAltDown()&&!e.mods.isPopupMenu())if(auto* depth=host->activeModulationAmount(*parameter)){modulationDrag=depth;modulationStart=depth->convertFrom0to1(depth->getValue());depth->beginChangeGesture();return;}
   if(e.mods.isPopupMenu()){popup=true;PopupMenu menu;menu.addItem(1,"Modulation inspector...");menu.addItem(2,"Reset control");Component::SafePointer<ResetControl<Base>> self(this);menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[self](int choice){if(!self||!self->parameter)return;if(choice==1){if(auto* h=self->modulationHost())h->inspectModulation(*self->parameter,*self);}else if(choice==2){if(self->customReset)self->customReset();else restoreParameter(*self->parameter,self->resetValue);}});return;}
  }
  popup=parameter&&e.mods.isPopupMenu();
  if(popup&&customReset){
   PopupMenu menu;menu.addItem(1,"Reset to default");
   Component::SafePointer<ResetControl<Base>> self(this);
   menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[self](int result){if(self&&result==1)self->customReset();});
  }else if(popup)resetMenu(*this,{parameter},"Reset to default",resetValue);else Base::mouseDown(e);
 }
 void mouseDrag(const MouseEvent& e)override{if(modulationDrag){const float v=juce::jlimit(-1.f,1.f,modulationStart-float(e.getDistanceFromDragStartY())/(e.mods.isShiftDown()?1600:160));modulationDrag->setValueNotifyingHost(modulationDrag->convertTo0to1(v));this->repaint();}else if(!popup)Base::mouseDrag(e);}
 void mouseUp(const MouseEvent& e)override{if(modulationDrag){modulationDrag->endChangeGesture();modulationDrag=nullptr;}else if(!popup)Base::mouseUp(e);popup=false;}
 ~ResetControl()override{if(modulationDrag)modulationDrag->endChangeGesture();}
 void mouseDoubleClick(const MouseEvent& e)override{if(!e.mods.isPopupMenu())Base::mouseDoubleClick(e);}
};
using ResetSlider=ResetControl<Slider>;
using ResetChoice=ResetControl<ComboBox>;
using ResetButton=ResetControl<TextButton>;
template<class Attachment>struct Bound:Attachment{
 template<class C>Bound(Tree& tree,const String& id,C& c):Attachment(tree,id,c){
  if(auto* b=dynamic_cast<ResetBinding*>(&c))b->parameter=tree.getParameter(id);
  c.getProperties().set("spaceStackParameterId",id);
 }
};
