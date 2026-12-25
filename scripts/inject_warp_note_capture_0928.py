"""Bounded, read-only capture of existing X note stage; CI-only."""
from pathlib import Path
root=Path('native-vst3/Source')
def edit(name,old,new):
    p=root/name;s=p.read_text();assert s.count(old)==1,(name,old,s.count(old));p.write_text(s.replace(old,new))
(root/'NoteStageCapture0928.h').write_text(Path('scripts/NoteStageCapture0928.h').read_text())
edit('PluginProcessor.h','#include "VoiceState.h"','#include "VoiceState.h"\n#include "NoteStageCapture0928.h"')
edit('PluginProcessor.h','    warpstudy::AggregateBank qaAggregate;', '    warpstudy::AggregateBank qaAggregate;\n    notestudy::Capture qaNoteCapture;')
edit('PluginProcessor.h','void qaAggregateReportForTesting(int scenario) const noexcept {qaAggregate.report(scenario);}',
     'void qaAggregateReportForTesting(int scenario) const noexcept {qaAggregate.report(scenario);qaNoteCapture.report(scenario);}')
edit('PluginProcessor.cpp','    qaAggregate.direct=std::getenv("INFINITY_QA_AGGREGATE_DIRECT")!=nullptr;',
'''    qaAggregate.direct=std::getenv("INFINITY_QA_AGGREGATE_DIRECT")!=nullptr;
    qaNoteCapture.prepare(aggregateRequested&&qaAggregate.direct&&useAvx2Saw&&renderOversampling==1
        &&std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr,maxSamples);''')
# Actual harness may prepare a maximum greater than the frame size: derive
# expected exact host callback size using the explicit existing suite flag
# rather than assuming prepareToPlay(maxSamples) equals callback size.
edit('PluginProcessor.cpp','&&std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr,maxSamples);',
'''&&std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128);
''')
edit('PluginProcessor.cpp','        if(qaAggregate.enabled)qaAggregate.advance();',
'''        if(qaAggregate.enabled)qaAggregate.advance();
        qaNoteCapture.beginFrame(qaAggregate.frame);''')
edit('PluginProcessor.cpp','        const auto sumVoice=[&](size_t slot,float l,float r){',
"""        const auto sumVoice=[&](size_t slot,float l,float r){
            qaNoteCapture.earlySum(slot,voices[slot],l,r);""")
edit('PluginProcessor.cpp','        const auto finishVoice=[&](Voice& v,float voiceL,float voiceR){',
'''        const auto finishVoice=[&](Voice& v,float voiceL,float voiceR){
            const auto qaSlot=size_t(&v-voices.data());
            auto* qaFinish=qaNoteCapture.on?qaNoteCapture.current[qaSlot]:nullptr;
            if(qaFinish){
                qaFinish->output[8]=voiceL;qaFinish->output[9]=voiceR;
                const auto& q=qaDrainSlots[qaSlot];
                qaFinish->lifecycleBefore={double(v.declickRemaining),double(v.declickLength),double(v.pressureFade),double(v.pressureLength),double(q.cursor),double(q.tailRemaining),v.tailL,v.tailR,v.lastL,v.lastR,v.env,double(v.active)};
#if defined(__x86_64__) || defined(_M_X64)
                qaFinish->postAfter=notestudy::Capture::postState(postVoiceBank,qaSlot);
#endif
            }''')
edit('PluginProcessor.cpp','            v.lastL=voiceL;v.lastR=voiceR;\n        };',
'''            v.lastL=voiceL;v.lastR=voiceR;
            if(qaFinish){
                const auto& q=qaDrainSlots[qaSlot];
                qaFinish->lifecycleAfter={double(v.declickRemaining),double(v.declickLength),double(v.pressureFade),double(v.pressureLength),double(q.cursor),double(q.tailRemaining),v.tailL,v.tailR,v.lastL,v.lastR,v.env,double(v.active)};
                qaNoteCapture.finish(qaSlot,voiceL,voiceR);
            }
        };''')
edit('PluginProcessor.cpp','            float filtered;\n            float filteredSide=0.0f;',
'''            notestudy::Record* qaNote=nullptr;
            if(qaNoteCapture.on){
#if defined(__x86_64__) || defined(_M_X64)
                if(!qaAgeOnsetFilter.mode||!useAvx2Saw||v.source!=0||filterMode>4)std::abort();
                const uint32_t flags=(stereoFilters?notestudy::Stereo:0u)|(draining?notestudy::Draining:0u)|
                    (v.released?notestudy::Released:0u)|(batchPost?notestudy::Batch:0u)|(matchFilter?notestudy::Match:0u)|
                    (voiced?notestudy::Circuit:0u)|(v.pressureFade>0?notestudy::Pressure:0u);
                qaNote=qaNoteCapture.begin(unsigned(voiceSlot),v.age,filterMode,flags,
                    {raw,rawSide,voiceG,voiceFc,voiceOnePole,voiceRes,voiceSignature,character,dcCoefficient,
                    double(secondary.mode),secondary.g,secondary.k,secondary.slew,secondary.a,signatureCoefficients.bass,
                    rawSub,bypass,bypassSide,foundation,drive,voltageBlend,0,0,delayedOnsetGain,0,0,density,voiceStereo,v.calibration.tuneA},
                    notestudy::settings(colour),notestudy::settings(voltageColour),notestudy::snapshot(downstream));
#else
                std::abort();
#endif
            }
            float filtered;
            float filteredSide=0.0f;''')
edit('PluginProcessor.cpp','            const float currentLevel=(1-ampVelocity+ampVelocity*v.velocity)',
'''            if(qaNote){qaNote->output[0]=filtered;qaNote->output[1]=filteredSide;}
            const float currentLevel=(1-ampVelocity+ampVelocity*v.velocity)''')
edit('PluginProcessor.cpp','            if(processedDrive!=0.0f){',
'''            if(qaNote){qaNote->input[notestudy::level]=level;qaNote->input[notestudy::processedDrive]=processedDrive;qaNote->input[notestudy::currentLevel]=currentLevel;}
            if(processedDrive!=0.0f){''')
edit('PluginProcessor.cpp','            float body=filtered+rawSub+bypass;',
'''            if(qaNote){qaNote->output[2]=filtered;qaNote->output[3]=filteredSide;}
            float body=filtered+rawSub+bypass;''')
edit('PluginProcessor.cpp','            float voiceL=voltageL*level,voiceR=voltageR*level;',
'''            if(qaNote){qaNote->output[4]=voltageL;qaNote->output[5]=voltageR;}
            float voiceL=voltageL*level,voiceR=voltageR*level;''')
edit('PluginProcessor.cpp','            if(useAvx2Saw&&v.source==0){\n                float centreWeight=0.f;',
'''            if(useAvx2Saw&&v.source==0){
                if(qaNote){qaNote->after=notestudy::snapshot(downstream);qaNote->output[6]=voiceL;qaNote->output[7]=voiceR;
                    qaNote->postBefore=notestudy::Capture::postState(postVoiceBank,voiceSlot);qaNote->flags|=notestudy::PostSeen;}
                float centreWeight=0.f;''')
edit('PluginProcessor.cpp','                if(batchPost){\n                    postFrame.audio[2*voiceSlot]=voiceL;',
'''                if(qaNote)qaNote->input[notestudy::centreWeight]=centreWeight;
                if(batchPost){
                    postFrame.audio[2*voiceSlot]=voiceL;''')
print("Note stage capture: exact native X prefilter->filter->colour->post inputs, states and outputs; no DSP change.")
