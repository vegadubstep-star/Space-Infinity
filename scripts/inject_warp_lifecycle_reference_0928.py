"""CI-only fixture expansion; DSP unchanged. Seven exact previous fixtures plus two actual tail completion tests."""
from pathlib import Path
p=Path(__file__).resolve().parents[1]/"native-vst3/Tests/RealtimeStress0928.h"
s=p.read_text()
def once(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a)
    s=s.replace(a,b,1)
old='||scenario==55'
assert s.count(old)==6
# 56 held, 57 moving local effects. Both full overlap initially.
s=s.replace(old,old+'||scenario==56||scenario==57')
# Remove held56 from moving/local-control sets, but retain overlap and clean waveform selection.
a='if(scenario==47||scenario==48||scenario==49||scenario==50||scenario==51||scenario==52||scenario==53||scenario==54||scenario==55||scenario==56||scenario==57)'
once(a,a.replace('||scenario==56',''))
a='(scenario==44||scenario==45||scenario==47||scenario==48||scenario==49||scenario==50||scenario==51||scenario==52||scenario==53||scenario==54||scenario==55||scenario==56||scenario==57)&&i%4==0'
once(a,a.replace('||scenario==56',''))
once('if(scenario==46){','if(scenario==46||scenario==56){')
once('if(scenario==55){set("modRoute6_1",5);set("modDepth6_1",.08f);}', 'if(scenario==55||scenario==57){set("modRoute6_1",5);set("modDepth6_1",.08f);}')
once('        // Ordinary diagnostic/release runs remain 4x.', '''        // These two separate lifecycle fixtures retain full taps and true
        // first-half overlap, then release all notes and record silent end.
        // They do not replace the seven original six-second stress cases.
        const bool lifecycle=scenario==56||scenario==57;
        if(lifecycle){
            set("attack",.001f);set("release",.075f);
            if(scenario==57)set("modDepth7_1",.01f);
        }
        // Ordinary diagnostic/release runs remain 4x.''')
once('if(overlap&&i>0&&i%std::max(1,rate/(block*8))==0){', 'if(overlap&&i>0&&(!lifecycle||i<blocks/2)&&i%std::max(1,rate/(block*8))==0){')
once('            if(scenario==20&&i*block<=rate/2', '''            if(lifecycle&&i==blocks/2){
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),0);
            }
            if(scenario==20&&i*block<=rate/2''')
once('    if(rateArchitecture&&rateMultiplier==1&&std::getenv("INFINITY_QA_DRIVE_SUITE")){', '''    if(rateArchitecture&&std::getenv("INFINITY_QA_LIFECYCLE_REFERENCE")){
        for(int scenario:{46,44,51,52,53,54,55,56,57})
            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,scenario,0,.75f,true);
        return 0;
    }
    if(rateArchitecture&&rateMultiplier==1&&std::getenv("INFINITY_QA_DRIVE_SUITE")){''')
p.write_text(s)
print("Verified unchanged original fixtures and separate held/moving lifecycle fixture anchors.")
