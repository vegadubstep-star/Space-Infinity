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
template<class Base>struct ResetControl:Base,ResetBinding{
 using Base::Base;
 bool popup=false;
 void mouseDown(const MouseEvent& e)override{
  popup=parameter&&e.mods.isPopupMenu();
  if(popup&&customReset){
   PopupMenu menu;menu.addItem(1,"Reset to default");
   Component::SafePointer<ResetControl<Base>> self(this);
   menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[self](int result){if(self&&result==1)self->customReset();});
  }else if(popup)resetMenu(*this,{parameter},"Reset to default",resetValue);else Base::mouseDown(e);
 }
 void mouseDrag(const MouseEvent& e)override{if(!popup)Base::mouseDrag(e);}
 void mouseUp(const MouseEvent& e)override{if(!popup)Base::mouseUp(e);popup=false;}
 void mouseDoubleClick(const MouseEvent& e)override{if(!e.mods.isPopupMenu())Base::mouseDoubleClick(e);}
};
using ResetSlider=ResetControl<Slider>;
using ResetChoice=ResetControl<ComboBox>;
using ResetButton=ResetControl<TextButton>;
template<class Attachment>struct Bound:Attachment{
 template<class C>Bound(Tree& tree,const String& id,C& c):Attachment(tree,id,c){
  if(auto* b=dynamic_cast<ResetBinding*>(&c))b->parameter=tree.getParameter(id);
 }
};
