from pathlib import Path
# Diagnostics only. Applied to the disposable CI checkout, never shipped in the VST3.
def patch(path, edits):
 p=Path(path);s=p.read_text()
 for a,b in edits:
  if s.count(a)!=1: raise RuntimeError(f"{path}: expected one anchor, got {s.count(a)}: {a[:100]}")
  s=s.replace(a,b,1)
 p.write_text(s)
patch("native-vst3/Source/SpaceStack/Routing.h",[
 (" double in=1,out=1,mix=1,alpha=.002;bool fresh=true;"," double in=1,out=1,mix=1,alpha=.002;bool fresh=true;\n double auditPreGuardPeak=0; unsigned long long auditGuardHits=0;"),
 ("   if(protect)y=std::clamp(y,-.988553,.988553);","   auditPreGuardPeak=std::max(auditPreGuardPeak,std::abs(y));\n   if(protect&&std::abs(y)>.988553)++auditGuardHits;\n   if(protect)y=std::clamp(y,-.988553,.988553);")
])
patch("native-vst3/Source/SpaceStack/Plugin.cpp",[
 (" std::atomic<bool> clipped[2]{};std::atomic<float> peaks[2]{};float post=1;"," std::atomic<bool> clipped[2]{};std::atomic<float> peaks[2]{};float post=1;\n float auditPeak[2]{};unsigned long long auditSamples=0;"),
 (" hit[0]|=std::abs(l[i])>=1;"," ++auditSamples;auditPeak[0]=std::max(auditPeak[0],std::abs(l[i]));auditPeak[1]=std::max(auditPeak[1],std::abs(r[i]));\n hit[0]|=std::abs(l[i])>=1;"),
 ("void prepare(int type,double sr){insertion={};","void prepare(int type,double sr){auditPeak[0]=auditPeak[1]=0;auditSamples=0;insertion={};"),
 (" double meterPower=0,meterAlpha=0,peakFall=1;"," float auditInputPeak=0,auditOutputPeak=0;unsigned long long auditFrames=0;\n double meterPower=0,meterAlpha=0,peakFall=1;"),
 ("{ScopedLock l(edit);sr=hz;meterPower=0;","{ScopedLock l(edit);sr=hz;auditInputPeak=auditOutputPeak=0;auditFrames=0;meterPower=0;"),
 ("master.input(L[i],R[i],in);dl[i]=L[i];dr[i]=R[i];","master.input(L[i],R[i],in);auditInputPeak=std::max({auditInputPeak,std::abs(L[i]),std::abs(R[i])});dl[i]=L[i];dr[i]=R[i];"),
 (" double samplePeak=std::max(std::abs(L[i]),std::abs(R[i]));"," ++auditFrames;auditOutputPeak=std::max({auditOutputPeak,std::abs(L[i]),std::abs(R[i])});\n double samplePeak=std::max(std::abs(L[i]),std::abs(R[i]));")
])
patch("native-vst3/Source/SpaceStackFx.h",[
 ("    int parameterCount() const;","    int parameterCount() const;\n    juce::var auditRackMeasurements() const;")
])
patch("native-vst3/Source/SpaceStackFx.cpp",[
 ("int SpaceStackFx::parameterCount()const{return impl->rack.getParameters().size();}",'''int SpaceStackFx::parameterCount()const{return impl->rack.getParameters().size();}
juce::var SpaceStackFx::auditRackMeasurements()const{
    // Only called after the offline render loop, on its owning thread.
    auto& rack=impl->rack;auto* result=new juce::DynamicObject;
    result->setProperty("frames",juce::int64(rack.auditFrames));
    result->setProperty("input_peak",double(rack.auditInputPeak));
    result->setProperty("output_pre_guard_peak",rack.master.auditPreGuardPeak);
    result->setProperty("output_peak",double(rack.auditOutputPeak));
    result->setProperty("guard_hits",juce::int64(rack.master.auditGuardHits));
    result->setProperty("guard_enabled",rack.protect->load()>.5f);
    juce::Array<juce::var> slots;
    rack.snapshot().each([&](int id,int kind){
      const auto& slot=*rack.slots[size_t(id)];auto* row=new juce::DynamicObject;
      row->setProperty("id",id);row->setProperty("kind",kind);
      row->setProperty("bypassed",slot.bypassed&&slot.bypassed->load()>.5f);
      row->setProperty("peak_l",double(slot.auditPeak[0]));row->setProperty("peak_r",double(slot.auditPeak[1]));
      row->setProperty("samples",juce::int64(slot.auditSamples));slots.add(juce::var(row));
    });
    result->setProperty("slots",slots);return juce::var(result);
}''')
])
patch("scripts/local-bank-audit-0928/LocalAudit.cpp",[
 ("p.takeOutputPeak();\n for(int pos=0;", "p.takeOutputPeak();\n std::array<float,9> legacyPeaks{};std::array<bool,9> legacyOver{};\n for(int stage=0;stage<9;++stage){p.effectPeak(stage);p.effectClipping(stage);}\n for(int pos=0;"),
 ("  raw=std::max(raw,double(p.takeOutputPeak()));","  raw=std::max(raw,double(p.takeOutputPeak()));\n  for(int stage=0;stage<9;++stage){legacyPeaks[size_t(stage)]=std::max(legacyPeaks[size_t(stage)],p.effectPeak(stage));legacyOver[size_t(stage)]|=p.effectClipping(stage);}"),

 ("need(energy>1.e-10&&raw>0&&peak>0,\"Silent/no pre-safety measurement\");p.releaseResources();",'''need(energy>1.e-10&&raw>0&&peak>0,"Silent/no pre-safety measurement");
 auto rackMeasurements=p.suiteFx().auditRackMeasurements();
 juce::Array<juce::var> legacy;
 for(int stage=0;stage<9;++stage){auto* row=new juce::DynamicObject;row->setProperty("stage",stage);row->setProperty("peak",double(legacyPeaks[size_t(stage)]));row->setProperty("overload",legacyOver[size_t(stage)]);legacy.add(juce::var(row));}
 juce::Array<juce::var> routes;
 const auto available=p.availableFlexibleTargets();
 for(int m=0;m<4;++m){
  auto* row=new juce::DynamicObject;
  const int source=m==3?10:m;juce::Array<juce::var> targets;int usable=0;
  for(int slot=0;slot<16;++slot){
   const int index=p.flexibleMacroTarget(m,slot);
   auto* depth=p.state.getRawParameterValue(SpaceInfinityProcessor::flexibleDepthId(source,slot));
   if(index<0||!depth||depth->load()==0)continue;
   const bool live=std::any_of(available.begin(),available.end(),[&](const auto& e){return e.first==index;});
   auto* target=new juce::DynamicObject;
   target->setProperty("id",p.state.state.getProperty(SpaceInfinityProcessor::flexibleTargetId(source,slot)).toString());
   target->setProperty("depth",double(depth->load()));target->setProperty("available",live);
   if(live)++usable;targets.add(juce::var(target));
  }
  row->setProperty("macro",m);row->setProperty("usable",usable);row->setProperty("targets",targets);
  routes.add(juce::var(row));
 }
 p.releaseResources();'''),
 ("out->setProperty(\"test\",t.name);","out->setProperty(\"rack\",rackMeasurements);out->setProperty(\"legacy_fx\",legacy);out->setProperty(\"macro_routes\",routes);\n out->setProperty(\"test\",t.name);")
])
patch("scripts/local-bank-audit-0928/generic_fixture.py",[
 ("  add(r,p);b=frame(r);","  for j,target in enumerate(('cutoff','release','res','SS_S1_fx9p11' if i else 'ampDecay')):\n   r.set(f'freeMacroTarget{j}_0',target);r.set(f'macroLabel{j}',f'QA {j+1}');p[f'freeMacro{j}']=0;p[f'freeMacroDepth{j}_0']=.10\n  add(r,p);b=frame(r);")
])
print("Diagnostic-only rack peak and macro route instrumentation installed")
