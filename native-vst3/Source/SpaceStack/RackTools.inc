// A/B stores one inactive chain. Only the host/session envelope carries it.
// History snapshots are flat and never recursively include history or A/B.
struct History{
 MemoryBlock current;
 std::vector<MemoryBlock> past,future;
 static void push(std::vector<MemoryBlock>& list,MemoryBlock data){
  list.push_back(std::move(data));size_t bytes=0;
  for(size_t i=list.size();i>0;--i){
   bytes+=list[i-1].getSize();
   if(list.size()-i>=40||(bytes>64000000&&i<list.size())){list.erase(list.begin(),list.begin()+i);break;}
  }
 }
};
History histories[2];MemoryBlock alternate;int bank=0;
ValueTree clipboard;
uint64_t signature(){
 ScopedLock guard(edit);uint64_t h=revision.load()*31u+order.locked;
 for(auto* p:getParameters()){float v=p->getValue();uint32_t u;std::memcpy(&u,&v,4);h=(h^u)*1099511628211ULL;}
 order.each([&](int id,int k){if(k==2)h=h*31+slots[id]->conv.revision.load();});
 return h;
}
uint64_t lastSignature=0;
void checkpoint(){
 ScopedLock guard(edit);auto& h=histories[bank];auto sig=signature();
 if(sig==lastSignature&&h.current.getSize())return;
 MemoryBlock now;captureState(now,false);lastSignature=sig;
 if(now==h.current)return;
 if(h.current.getSize())History::push(h.past,std::move(h.current));
 h.current=std::move(now);h.future.clear();
}
void travel(bool redo){
 ScopedLock guard(edit);checkpoint();auto& h=histories[bank];
 auto& from=redo?h.future:h.past;auto& to=redo?h.past:h.future;
 if(from.empty())return;
 History::push(to,std::move(h.current));h.current=std::move(from.back());from.pop_back();
 restore(h.current.getData(),int(h.current.getSize()),false);lastSignature=signature();
}
void compare(int next){
 ScopedLock guard(edit);if(next==bank)return;checkpoint();
 // JUCE retains the size of a moved-from MemoryBlock. Swap with an empty
 // block so equal-length A and B snapshots always have valid storage.
 MemoryBlock incoming;incoming.swapWith(alternate);alternate=histories[bank].current;bank=next;
 if(incoming.getSize())restore(incoming.getData(),int(incoming.getSize()),false);
 else ++revision;
 checkpoint();updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}
ValueTree module(int id){
 ScopedLock guard(edit);if(order.index(id)<0)return {};
 ValueTree t("SpaceModule");t.setProperty("version",1,nullptr);t.setProperty("kind",order.kind[id],nullptr);
 auto pre=prefix(id);
 for(auto* p:getParameters())if(auto* q=dynamic_cast<AudioProcessorParameterWithID*>(p))if(q->paramID.startsWith(pre)){
  ValueTree v("P");v.setProperty("key",q->paramID.substring(pre.length()),nullptr);
  v.setProperty("value",double(p->getValue()),nullptr);t.appendChild(v,nullptr);
 }
 if(order.kind[id]==2)slots[id]->conv.save(t);
 return t;
}
bool applyModule(int id,const String& uid,ValueTree t,bool browsing=false){
 ScopedLock guard(edit);
 if(order.index(id)<0||slots[id]->uid!=uid||!t.hasType("SpaceModule")||t["version"].toString()!="1"||t["kind"].toString()!=String(order.kind[id]))return false;
 std::map<RangedAudioParameter*,float> values;
 for(auto v:t){
  auto* p=state.getParameter(prefix(id)+v["key"].toString());auto s=v["value"].toString();char* end=nullptr;
  double x=std::strtod(s.toRawUTF8(),&end);
  if(!v.hasType("P")||!p||s.isEmpty()||*end||!std::isfinite(x)||x<0||x>1||!values.emplace(p,float(x)).second)return false;
 }
 // Module snapshots contain every slot parameter, including unused effects.
 // Accept complete older layouts only. Missing steep switches must
 // restore the original response, even over a previously steep band.
 auto missing=slots[id]->state.cache.size()-values.size();
 auto supply=[&](String key){
  auto* p=state.getParameter(prefix(id)+key);
  return p&&values.emplace(p,p->getDefaultValue()).second;
 };
 if(missing>=9 && !values.count(state.getParameter(prefix(id)+"irLowHz"))){
  for(int j=0;j<3;j++)if(!supply(cv::keys[21+j])||!supply(fx5::key(9,20+j))||!supply(fx5::key(10,22+j)))return false;
  missing-=9;
 }
 if(missing==2||missing==14||missing==35||missing==44||missing==52){
  if(!supply("wetView")||!supply("wetSource"))return false;
  missing-=2;
 }
 if(missing==12||missing==33||missing==42||missing==50){
  for(int j=0;j<4;j++)if(!supply(cv::keys[17+j])||!supply(fx5::key(9,16+j))||!supply(fx5::key(10,18+j)))return false;
  missing-=12;
 }
 if(missing==21||missing==30||missing==38){
  for(int i=149;i<170;i++)if(!supply(fx5::key(6,i)))return false;
 }
 if(missing==30||missing==38){
  for(int i=0;i<3;i++)if(!supply(fx5::key(9,13+i))||!supply(fx5::key(10,15+i)))return false;
  for(auto key:{"irBass","irMid","irTreble"})if(!supply(key))return false;
 }
 if(values.size()+8==slots[id]->state.cache.size()){
  for(int i=13;i<=20;i++){
   auto* src=state.getParameter(prefix(id)+fx5::key(8,2+(i-13)%4));
   auto* dst=state.getParameter(prefix(id)+fx5::key(8,i));
   if(!values.count(src)||values.count(dst))return false;
   values.emplace(dst,values.at(src));
  }
 }
 if(values.size()!=slots[id]->state.cache.size())return false;
 if(order.kind[id]==2&&!cv::Unit::validEmbedded(t))return false;
 checkpoint();
 if(browsing&&order.kind[id]==3)for(int i:{7,8})values.erase(state.getParameter(prefix(id)+fx5::key(3,i)));
 if(order.kind[id]==2)slots[id]->conv.restore(t);
 for(auto& v:values)if(v.first->getValue()!=v.second){v.first->beginChangeGesture();v.first->setValueNotifyingHost(v.second);v.first->endChangeGesture();}
 updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));checkpoint();return true;
}
