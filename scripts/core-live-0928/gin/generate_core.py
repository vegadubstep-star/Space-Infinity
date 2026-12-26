"""Generate separate Gin-derived dry core from the exact original research
downstream and control implementation. Legacy files are not overwritten."""
from pathlib import Path
base=Path(__file__).resolve().parent
live=base.parent/'live'
def original(name): return (live/name).read_text()
def replace(s, old, new):
    assert s.count(old)==1,old[:100]
    return s.replace(old,new)
# The original scalar downstream is the reference, only source arithmetic
# changes. Keep original B ordered M/S subtraction and tap headroom.
s=original('GroupMajorReference.h').replace('#include "GroupMajorFrame.h"','#include "GinSourceTile.h"').replace('namespace groupmajorcore {','namespace gingraft {')
s=replace(s,'inline void renderReference(const Input& in,par::Output& out) noexcept {','inline void renderReference(const groupmajorcore::Input& in,par::Output& out,const SourceTile& source,int taps) noexcept {')
a=s.index('                float m=raw,w=side,gain=ctl.gain[o];')
b=s.index('                raw+=m;side+=w;',a)
s=s[:a]+'''                float m=raw+source.mid[o][k][j],w=side+source.side[o][k][j];
                m-=raw;w-=side;
                s.sig.oscillator(o,m,w,c.signature,taps,true,c.sig,ctl.rate*f.rate);
'''+s[b:]
(base/'GinDownstreamReference.h').write_text(s)
# Keep all the existing analogue stage implementation unchanged; reuse State
# instead of generating a competing filter. New source is already rendered
# into immutable per-age M/S arrays before the original per-note filters.
s=original('GroupMajorCohort.h')
a=s.index('template<bool pairs> void render')
b=s.index('    bank.pack(voices,c);',a)
s=s[a:b]+s[b:s.index('\n}\n}\n}',b)+2]
s=s.replace('template<bool pairs> void render(const groupmajorcore::Input& in,par::Output& out) noexcept {','inline void render(const groupmajorcore::Input& in,par::Output& out,const SourceTile& source,int taps) noexcept {')
s=replace(s,'    Phases phase[2];Pitch pitch;State bank;bank.unpack(voices,c,in.first);\n    for(int j=0;j<8;++j)for(int o=0;o<2;++o)for(int t=0;t<16;++t)phase[o].v[t][j]=voices[j].phase.p[o][t];','    groupmajorco::stage::State bank;bank.unpack(voices,c,in.first);\n    const float headroom=1-.06f*c.signature*std::clamp((taps-1)*(1.f/15),0.f,1.f);')
a=s.index('            auto m=raw,w=side,gain=')
b=s.index('        }\n        alignas(32) float subs',a)
s=s[:a]+'''            const auto m=add(raw,_mm256_load_ps(source.mid[o][k])),w=add(side,_mm256_load_ps(source.side[o][k]));
            raw=add(raw,mul(cohort::s(headroom),bank.body.tone(o,0,0,sub(m,raw),c.signature,c.sig)));
            side=add(side,mul(cohort::s(headroom),bank.body.tone(o,1,0,sub(w,side),c.signature,c.sig)));
'''+s[b:]
s=replace(s,'    for(int j=0;j<8;++j){for(int o=0;o<2;++o)for(int t=0;t<16;++t)voices[j].phase.p[o][t]=phase[o].v[t][j];out.states[j]=voices[j];}','    for(int j=0;j<8;++j)out.states[j]=voices[j];')
(base/'GinDownstream.h').write_text('#pragma once\n#include "GroupMajorCohort.h"\n#include "GinSourceTile.h"\nnamespace gingraft {\nusing namespace cohort;\n'+s+'\n}\n')
# Original complete control timeline and lifecycle inherited by source:
# no time stepping, lookahead, hidden pressure fades, or rate reductions.
s=original('HotControlEngine.h').replace('namespace hotcontrollive {','namespace ginlive {').replace('#include "GroupMajorReference.h"','#include "GinDownstreamReference.h"\n#include "GinDownstream.h"')
s=replace(s,'    const bool vector;','    const bool vector;\n    const int taps;\n    const gingraft::TableBank& bank;\n    uint64_t sourceValues=0,sourceVectorValues=0;')
s=replace(s,'bool simd,int tile=64)','bool simd,int tile,const gingraft::TableBank& sourceBank,int tapCount)')
s=replace(s,'slice(tile),vector(simd){','slice(tile),vector(simd),taps(tapCount),bank(sourceBank){\n        assert(taps>=1&&taps<=gingraft::tapsMax&&bank.rate==format.rate);')
s=replace(s,'        if(params.empty()||out.size()!=params.size()*8)return false;','''        if(params.empty()||out.size()!=params.size()*8)return false;
        for(const auto& p:params)if(!std::isfinite(p.pitchMotion)||std::abs(p.pitchMotion)>1.f||
            !std::isfinite(p.ginDetune)||p.ginDetune<0||p.ginDetune>2.f||
            !std::isfinite(p.ginSpread)||p.ginSpread<0||p.ginSpread>1.f)return false;''')
s=replace(s,'    groupmajorcore::Input in{};','''    groupmajorcore::Input in{};
    gingraft::SourceTile source{};
    std::array<gingraft::Detune,par::maxFrames> detune{};
    gingraft::Detune lastDetune{};
    float lastRange=-1,lastSpread=-1;''')
# Note pitch still evaluated at original age; fixed conservative band means
# redundant per-age LOD log2 isn't required for the clean Gin source.
s=s.replace('q.base=pitchSemitones==0?c.baseLod:std::log2(q.rate*1024.);','q.base=0;')
s=s.replace('q.pitch.base[j]=pitchSemitones==0?c.baseLod:std::log2(q.pitch.rate[j]*1024.);','q.pitch.base[j]=0;')
s=replace(s,'        in.ctx=&context;in.packed=tape.data();in.count=n;','''        in.ctx=&context;in.packed=tape.data();in.count=n;
        for(int k=0;k<n;++k){
            const auto& p=params[size_t((offset+k)/4)];
            if(p.ginDetune!=lastRange||p.ginSpread!=lastSpread){
                lastRange=p.ginDetune;lastSpread=p.ginSpread;
                lastDetune=gingraft::Detune::make(taps,lastRange,lastSpread);
            }
            detune[k]=lastDetune;
        }''')
s=replace(s,'                if(vector&&all){faststage::mathCalls=faststage::mathFalls=0;groupmajorco::stage::render<false>(in,result);mathValues+=faststage::mathCalls;mathFallbacks+=faststage::mathFalls;count.vectorAges+=uint64_t(n)*8;}\n                else{groupmajorcore::renderReference(in,result);for(int k=0;k<n;++k)count.scalarAges+=std::popcount(tape[k].group.active);}','''                int midi[8];for(int j=0;j<8;++j)midi[j]=control[first+j].midi;
                source.evaluated=source.vectorEvaluated=0;
                if(vector)source.prepare<true>(bank,in,detune.data(),midi,taps);
                else source.prepare<false>(bank,in,detune.data(),midi,taps);
                sourceValues+=source.evaluated;sourceVectorValues+=source.vectorEvaluated;
                if(vector&&all){faststage::mathCalls=faststage::mathFalls=0;gingraft::render(in,result,source,taps);mathValues+=faststage::mathCalls;mathFallbacks+=faststage::mathFalls;count.vectorAges+=uint64_t(n)*8;}
                else{gingraft::renderReference(in,result,source,taps);for(int k=0;k<n;++k)count.scalarAges+=std::popcount(tape[k].group.active);}''')
(base/'GinCoreEngine.h').write_text(s)
