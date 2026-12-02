#include "PluginProcessor.h"
namespace {
studio::EditableCurve flatGate(){studio::EditableCurve c;c.count=2;c.x[1]=1;c.y[0]=c.y[1]=1;return c;}
float gateFinite(const juce::var& v,float fallback){const float f=float(v);return std::isfinite(f)?f:fallback;}
}
studio::EditableCurve SpaceInfinityProcessor::activeGateCurve()const{
    studio::EditableCurve c;c.count=juce::jlimit(2,33,int(state.getRawParameterValue("gateCurveCount")->load()));
    for(int i=0;i<33;++i){c.x[size_t(i)]=gateCurveParameters[0][size_t(i)]->load();c.y[size_t(i)]=gateCurveParameters[1][size_t(i)]->load();c.bend[size_t(i)]=gateCurveParameters[2][size_t(i)]->load();}return c;
}
void SpaceInfinityProcessor::resetGateShapes(){
    const juce::SpinLock::ScopedLockType lock(gateShapeLock);for(auto& c:storedGateShapes)c=flatGate();gateEditingSlot.store(0);gateShapeTransfer.store(false);state.state.removeProperty("gateShapeBank",nullptr);state.state.removeProperty("gateEditorSlot",nullptr);
}
std::array<studio::EditableCurve,12> SpaceInfinityProcessor::gateShapesForAudio(){
    {const juce::SpinLock::ScopedTryLockType lock(gateShapeLock);if(lock.isLocked())audioGateShapes=storedGateShapes;}
    if(!gateShapeTransfer.load(std::memory_order_acquire))audioGateShapes[size_t(gateEditingSlot.load())]=activeGateCurve();return audioGateShapes;
}
void SpaceInfinityProcessor::selectGateShape(int index){
    if(state.getRawParameterValue("gateMode")->load()<.5f)useGateCurveFromSteps();index=juce::jlimit(0,11,index);const int previous=gateEditingSlot.load();if(index==previous)return;gateShapeTransfer.store(true,std::memory_order_release);const auto current=activeGateCurve();studio::EditableCurve next;
    {const juce::SpinLock::ScopedLockType lock(gateShapeLock);storedGateShapes[size_t(previous)]=current;next=storedGateShapes[size_t(index)];}
    const auto set=[this](const juce::String& id,float v){auto* a=state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(v));a->endChangeGesture();};
    set("gateCurveCount",float(next.count));for(int i=0;i<33;++i){const auto n=juce::String(i);set("gateCurveX"+n,next.x[size_t(i)]);set("gateCurveY"+n,next.y[size_t(i)]);set("gateCurveBend"+n,next.bend[size_t(i)]);}
    gateEditingSlot.store(index);state.state.setProperty("gateEditorSlot",index,nullptr);gateShapeTransfer.store(false,std::memory_order_release);
}
juce::String SpaceInfinityProcessor::gateShapeState()const{
    std::array<studio::EditableCurve,12> shapes;{const juce::SpinLock::ScopedLockType lock(gateShapeLock);shapes=storedGateShapes;}shapes[size_t(gateEditingSlot.load())]=activeGateCurve();juce::Array<juce::var> result;
    for(const auto& c:shapes){auto* row=new juce::DynamicObject;row->setProperty("count",c.count);juce::Array<juce::var> x,y,b;for(int i=0;i<c.count;++i){x.add(c.x[size_t(i)]);y.add(c.y[size_t(i)]);b.add(c.bend[size_t(i)]);}row->setProperty("x",x);row->setProperty("y",y);row->setProperty("bend",b);result.add(juce::var(row));}return juce::JSON::toString(juce::var(result),true);
}
void SpaceInfinityProcessor::restoreGateShapes(){
    std::array<studio::EditableCurve,12> shapes;for(auto& c:shapes)c=flatGate();const auto text=state.state.getProperty("gateShapeBank").toString();const auto data=text.length()<100000?juce::JSON::parse(text):juce::var{};
    if(const auto* rows=data.getArray())for(int s=0;s<juce::jmin(12,rows->size());++s){const auto& row=(*rows)[s];if(!row.isObject())continue;auto& c=shapes[size_t(s)];c.count=juce::jlimit(2,33,int(row["count"]));for(int i=0;i<c.count;++i){const auto n=size_t(i);c.x[n]=i==0?0:i==c.count-1?1:juce::jlimit(c.x[n-1]+.0001f,1-float(c.count-i-1)*.0001f,gateFinite(row["x"][i],float(i)/float(c.count-1)));c.y[n]=juce::jlimit(0.0f,1.0f,gateFinite(row["y"][i],1));c.bend[n]=juce::jlimit(-1.0f,1.0f,gateFinite(row["bend"][i],0));}}
    const int slot=juce::jlimit(0,11,int(state.state.getProperty("gateEditorSlot",0)));shapes[size_t(slot)]=activeGateCurve();{const juce::SpinLock::ScopedLockType lock(gateShapeLock);storedGateShapes=shapes;}gateEditingSlot.store(slot);gateShapeTransfer.store(false);
}
