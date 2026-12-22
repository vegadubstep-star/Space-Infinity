"""Draft, separate diagnostic-only source overlay on exact C17; never use measured timing or release binaries."""
import hashlib,pathlib,sys
def git_blob_sha(p):
 data=p.read_bytes()
 return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
p,h=map(pathlib.Path,sys.argv[1:])
if git_blob_sha(p)!="a9354b25b14365293db3903a67765c8bd0361a74" or git_blob_sha(h)!="49a76173f455c6efa43e6c1c80388bfeb2f2f69d":
 raise ValueError("expected exact C17 processor and RealtimeStress0928.h; inspect/rebase before editing")
s=p.read_text()
def rep(a,b,count=1):
 global s
 if s.count(a)!=count:raise ValueError((a,s.count(a),count))
 s=s.replace(a,b)
rep('#include "PluginProcessor.h"','#include "PluginProcessor.h"\n#include "RealtimeTapCoverage.h"')
rep('const infinity::renderdispatch::Snapshot& dispatch){','const infinity::renderdispatch::Snapshot& dispatch){\n    namespace cov=infinity::rtcoverage;')
rep('for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);',
    'for(int s=0;s<b.getNumSamples();++s){\n        cov::beginFrame(SynthOnly);\n        const auto& scalar=scalarFrame.next(readScalarFrame);')
rep('auto& v=voices[voiceSlot];\n            if(!v.active&&v.retireRemaining<=0)', 'auto& v=voices[voiceSlot];\n            cov::enteredNote(v.active,v.released,v.retireRemaining>0,v.source==0);\n            if(!v.active&&v.retireRemaining<=0)')
rep('if(gain==0.0f){\n                    rememberWarp();phase+=rate*rates[0];','if(gain==0.0f){\n                    cov::phaseOnly(oscIndex);\n                    rememberWarp();phase+=rate*rates[0];')
rep('const float stackLevel=gain*widthBalance*stackInverseNorm[size_t(oscillator)];',
    '''const float stackLevel=gain*widthBalance*stackInverseNorm[size_t(oscillator)];
                cov::stack(oscIndex,geometry.total,stackLevel,geometry.weights,rate,rates,
                    0.5198603854*spreadDelta*detuneScale,geometry.spread,cleanVco,
                    sparseEligible&&stackLevel*stackMinWeight[oscIndex]>0.f,false);''')
# Not used inside the default C17 diagnostic fixtures, but count actual
# deferred packet lanes when dispatched, not when staging temporary state.
rep('const infinity::PackedFrameRead packedFrame{flatFirst,flatSecond,frame.frameMix};',
    '''const infinity::PackedFrameRead packedFrame{flatFirst,flatSecond,frame.frameMix};
                    for(size_t lane=0;lane<lanes;++lane)
                        cov::stack(unsigned(osc),geometry.total,level[lane],geometry.weights,rates[lane],ratios,
                            0.,geometry.spread,cleanVco,false,true);''')
rep('right[s]=matchedSaturation[1];\n        }\n    }\n    for(size_t lfo=0;', 'right[s]=matchedSaturation[1];\n        }\n        cov::endFrame();\n    }\n    for(size_t lfo=0;')
processor=s

s=h.read_text()
rep('#include "../Source/PluginProcessor.h"','#include "../Source/PluginProcessor.h"\n#include "../Source/RealtimeTapCoverage.h"')
rep('    std::ofstream csv(out.getChildFile("callbacks.csv").getFullPathName().toStdString());',
    '''    std::ofstream coverage(out.getChildFile("tap-coverage.csv").getFullPathName().toStdString());
    infinity::rtcoverage::header(coverage);
    std::ofstream csv(out.getChildFile("callbacks.csv").getFullPathName().toStdString());''')
rep('            if(scenario==23){set("attack",.025f);set("release",.9f);set("osc2Wave",0);}',
    '''            if(scenario==23){set("attack",.025f);set("release",.9f);set("osc2Wave",0);}
            // Add new distinct both-follow fixtures: original scenario 0/2
            // wave37 has sine B. Do not relabel or change historical rows.
            if(scenario==38||scenario==39)set("osc2Wave",0);''')
rep('if(scenario==2&&i%4==0)', 'if((scenario==2||scenario==39)&&i%4==0)')
rep('        for(int i=0;i<blocks;++i){\n            midi.clear();','        infinity::rtcoverage::reset();\n        for(int i=0;i<blocks;++i){\n            midi.clear();')
rep('        if(peak<1.e-6f)throw std::runtime_error("silent test");',
    '''        const int waveBChoice=int(p->state.getRawParameterValue("osc2Wave")->load());
        const int waveA=int(p->state.getRawParameterValue("wave")->load());
        const int source=int(p->state.getRawParameterValue("source")->load());
        infinity::rtcoverage::write(coverage,rate,block,voices,notes,scenario,wave,source,waveA,
            waveBChoice==0?waveA:waveBChoice-1,blocks*block,detune);
        const auto& cv=infinity::rtcoverage::session;
        if(cv.frames!=uint64_t(blocks)*block*4)throw std::runtime_error("coverage: not 4x internal frame count");
        if(wave>=0&&voices==16&&(scenario==0||scenario==2||scenario==38||scenario==39)){
            const uint64_t full=notes==1?cv.full1:notes==4?cv.full4:notes==8?cv.full8:notes==16?cv.full16:0;
            if(full<uint64_t(rate)/2)throw std::runtime_error("coverage: fewer than 125ms simultaneous full-weighted 16x2 synth stacks");
        }
        if(scenario==23&&voices==16&&cv.full24release16<uint64_t(rate))
            throw std::runtime_error("coverage: fewer than 250ms simultaneous 768 weighted nominal taps incl 16 release notes");
        if(wave>=0&&scenario==7&&cv.osc[1].weighted!=0)
            throw std::runtime_error("coverage: disabled Osc B generated weighted taps");
        if(wave>=0&&scenario==8&&cv.osc[0].weighted!=0)
            throw std::runtime_error("coverage: disabled Osc A generated weighted taps");
        if(peak<1.e-6f)throw std::runtime_error("silent test");''')
start=s.index('    // Compact repeated ABBA harness.')
end=s.index('    return 0;',s.index('    // Explicit allocation-sensitive cases',start))
s=s[:start]+'''    // Independent exact workload census. Timing rows in callbacks.csv
    // are instrumentation-perturbed and must never be used for acceptance.
    for(int rate:{44100,48000,96000})for(int wave:{0,37}){
       for(int count:{1,4,7,8,12,16})measure(rate,128,count,8,0,wave,.75f,false);
       for(int scenario:{2,13,23,38,39})measure(rate,128,16,8,scenario,wave,.75f,false);
       for(int notes:{1,4,16})measure(rate,128,16,notes,38,wave,.75f,false);
    }
    for(int scenario:{7,8,9,10})measure(48000,128,16,8,scenario,0,.75f,false);
    for(int scenario:{3,4,18,19,24,25,28})measure(48000,128,16,8,scenario,0,.75f,false);
    measure(48000,128,16,4,36,-1,.75f,false);
    measure(48000,128,1,8,32,-1,0.f,false);
'''+s[end:]
p.write_text(processor)
h.write_text(s)
