#include "NoteStageCapture0928.h"
#include <cassert>
int main(){
    using namespace notestudy;
    // Exact identity state round-trip on distinct values, with representable
    // float fields, actual original types and off-callback count capture.
    Stage stage(State{}); stage.svf.prepare(.11,1.1);stage.svfCascade.prepare(.2,1.4);
    stage.filterState[0]=.172;stage.filterSideState[1]=-.031;
    stage.cutoff=.03f;stage.stereoSide=.02f;stage.signature.filterBass={.023f,-.05f};
    stage.secondaryFilter.channel[0].ic2=.23;stage.secondaryFilter.weights={.1f,.2f,.3f,.4f};stage.secondaryFilter.k=.123f;
    stage.colour.memory={.2f,.03f};stage.voltageColour.output={-.3f,.21f};
    auto snap=snapshot(stage);assert(snapshot(Stage(snap))==snap);
    // Independently authored direct onepole, then actual secondary off and
    // original colour bypass. Exercise serialized fields, report and replay.
    Capture c;c.prepare(true,128);c.beginFrame(1);auto before=snapshot(Stage(State{}));
    Stage v(before);
    Values input{};input[raw]=.22f;input[side]=-.17f;input[onePole]=.2f;input[res]=.12f;
    input[level]=.14f;input[onset]=.3f;input[secK]=1.41421356f;input[secA]=1;input[secSlew]=1;input[blend]=0;
    auto* r=c.begin(0,1,0,Stereo,input,settings({}),settings({}),before);assert(r);
    const float m=float(input[raw]),s=float(input[side]),a=float(input[onePole]),rr=float(input[res]);
    v.cutoff+=a*(m*(1+rr*.7f)-v.cutoff);v.stereoSide+=a*(s*(1+rr*.7f)-v.stereoSide);
    float f=v.cutoff,fs=v.stereoSide;v.secondaryFilter.process(f,fs,{0,0,1.41421356f,1,1});
    const float l=f+fs,right=f-fs;
    float vl=l*float(input[level]),vr=right*float(input[level]);vl*=float(input[onset]);vr*=float(input[onset]);
    r->after=snapshot(v);r->output={f,fs,f,fs,l,right,vl,vr,vl,vr,0,0};
    r->flags|=PostSeen;r->lifecycleAfter[8]=vl;r->lifecycleAfter[9]=vr;c.finish(0,vl,vr);assert(replay(*r));assert(c.replayPost(*r));
    c.report(999);c.beginFrame(2);
}
