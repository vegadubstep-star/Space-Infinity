"""CI-only W age packet consolidation. V's DSP and lifecycle unchanged."""
from pathlib import Path
root=Path("native-vst3")
h=root/"Source/PluginProcessor.h"
c=root/"Source/PluginProcessor.cpp"
t=root/"Tests/RealtimeStress0928.h"
def edit(path,replacements):
    s=path.read_text()
    for a,b in replacements:
        assert s.count(a)==1,(path,a,s.count(a))
        s=s.replace(a,b)
    path.write_text(s)
edit(h,[
("        Voice downstream{};", """        struct ControlPacket {
            NoisePacket noise{};
            warpstudy::AgeGainProbe::Packet gain{};
            warpstudy::AgeOnsetFilterProbe::Packet filter{};
            std::array<double,2> frequency{};
        };
        std::array<ControlPacket,32> ageRing{};
        uint64_t packetAge=0,packetLast=0,packetN=0;
        bool packetLive=false;
        Voice downstream{};"""),
("    std::array<uint64_t,5> qaPitchCounts{};","    bool qaAgePacket=false;\n    std::array<uint64_t,5> qaAgePacketCounts{}; // visits, starts, startup, valid, steals\n    std::array<uint64_t,5> qaPitchCounts{};"),
("    bool qaPitchDependencyForTesting() const noexcept", "    bool qaAgePacketForTesting() const noexcept {return qaAgePacket;}\n    auto qaAgePacketCountsForTesting() const noexcept {return qaAgePacketCounts;}\n    bool qaPitchDependencyForTesting() const noexcept")
])
edit(c,[
('    for(auto& q:qaDrainSlots)q=QADrainSlot{};qaDrainCounts={};', '''    qaAgePacket=std::getenv("INFINITY_QA_AGE_PACKET")!=nullptr;qaAgePacketCounts={};
    if(qaAgePacket&&!(qaPitchDependency&&qaDrain&&qaNoiseAge&&ageGainMode==1&&ageOnsetFilterMode==2))std::abort();
    for(auto& q:qaDrainSlots)q=QADrainSlot{};qaDrainCounts={};'''),
('''            if(ga.n<32||ga.n!=fi.n||ga.age!=uint64_t(found->age)||fi.age!=ga.age||
               q.frequencyCursor!=(ga.n&31u))''','''            const uint64_t age=qaAgePacket?q.packetAge:ga.age;
            const uint64_t n=qaAgePacket?q.packetN:ga.n;
            if(n<32||age!=uint64_t(found->age)||
               (qaAgePacket?!q.packetLive:(ga.n!=fi.n||fi.age!=ga.age||q.frequencyCursor!=(ga.n&31u))))'''),
('''                const auto ix=(ga.n+i)&31u;
                auto& packet=q.pending[i];
                packet.gain=ga.ring[ix];packet.filter=fi.ring[ix];packet.frequency=q.frequency[ix];
                if(qaNoiseAge)packet.noise=q.noise[ix];''','''                const auto ix=(n+i)&31u;
                auto& packet=q.pending[i];
                if(qaAgePacket){
                    const auto& a=q.ageRing[ix];
                    packet.gain=a.gain;packet.filter=a.filter;packet.frequency=a.frequency;packet.noise=a.noise;
                }else{
                    packet.gain=ga.ring[ix];packet.filter=fi.ring[ix];packet.frequency=q.frequency[ix];
                    if(qaNoiseAge)packet.noise=q.noise[ix];
                }'''),
('if(!bank.live||bank.age!=ga.age||bank.n!=ga.n)', 'if(!bank.live||bank.age!=age||bank.n!=n)'),
('            if(qaDrainCount)++qaDrainCounts[0];','            if(qaDrainCount){++qaDrainCounts[0];if(qaAgePacket)++qaAgePacketCounts[4];}'),
('        q.frequencyCursor=0;if(qaNoiseAge)q.noise={};','        if(!qaAgePacket){q.frequencyCursor=0;if(qaNoiseAge)q.noise={};}'),
('            auto& drainSlot=qaDrainSlots[voiceSlot];','''            auto& drainSlot=qaDrainSlots[voiceSlot];
            const bool packetFresh=qaAgePacket&&(!drainSlot.packetLive||drainSlot.packetAge!=uint64_t(v.age));
            if(qaAgePacket){
                if(packetFresh){drainSlot.packetAge=uint64_t(v.age);drainSlot.packetN=0;drainSlot.packetLive=true;}
                else if(drainSlot.packetLast+1!=qaAggregate.frame)std::abort();
                drainSlot.packetLast=qaAggregate.frame;
            }
            auto& agePacket=drainSlot.ageRing[drainSlot.packetN&31u];
            const bool packetValid=qaAgePacket&&drainSlot.packetN>=32;'''),
('''                drainSlot.frequency[drainSlot.frequencyCursor]={freq*tune1,freq*tune2};
                drainSlot.frequencyCursor=(drainSlot.frequencyCursor+1)&31u;''','''                if(qaAgePacket)agePacket.frequency={freq*tune1,freq*tune2};
                else{
                    drainSlot.frequency[drainSlot.frequencyCursor]={freq*tune1,freq*tune2};
                    drainSlot.frequencyCursor=(drainSlot.frequencyCursor+1)&31u;
                }'''),
('''                const auto delayed=drainSlot.noise[ix];
                drainSlot.noise[ix]=noisePacket;''','''                const auto delayed=qaAgePacket?(packetValid?agePacket.noise:QADrainSlot::NoisePacket{}):drainSlot.noise[ix];
                if(qaAgePacket)agePacket.noise=noisePacket;
                else drainSlot.noise[ix]=noisePacket;'''),
('''                const auto delayed=qaAgeOnsetFilter.tick(unsigned(voiceSlot),uint64_t(v.age),qaAggregate.frame,
                    {voiceG,voiceFc,voiceOnePole,voiceRes,onset});''','''                const warpstudy::AgeOnsetFilterProbe::Packet input{voiceG,voiceFc,voiceOnePole,voiceRes,onset};
                warpstudy::AgeOnsetFilterProbe::Packet delayed;
                if(qaAgePacket){
                    delayed=packetValid?agePacket.filter:input;
                    if(!packetValid)delayed.onset=0;
                    agePacket.filter=input;
                    if(qaAgeOnsetFilter.count){
                        auto& c=qaAgeOnsetFilter.counts;
                        ++c[0];if(packetFresh)++c[1];++c[packetValid?3:2];
                        if(packetValid){if(delayed.fc!=input.fc)++c[4];if(delayed.res!=input.res)++c[5];if(delayed.onset!=input.onset)++c[6];}
                    }
                }else delayed=qaAgeOnsetFilter.tick(unsigned(voiceSlot),uint64_t(v.age),qaAggregate.frame,input);'''),
('''                const auto delayed=qaAgeGain.tick(unsigned(voiceSlot),uint64_t(v.age),qaAggregate.frame,{currentLevel,processedDrive});''','''                const warpstudy::AgeGainProbe::Packet input{currentLevel,processedDrive};
                warpstudy::AgeGainProbe::Packet delayed;
                if(qaAgePacket){
                    delayed=packetValid?agePacket.gain:warpstudy::AgeGainProbe::Packet{};
                    agePacket.gain=input;++drainSlot.packetN;
                    if(qaAgeGain.count){auto& c=qaAgeGain.counts;++c[0];if(packetFresh)++c[1];++c[packetValid?3:2];if(delayed.drive!=0)++c[4];}
                    if(qaDrainCount){++qaAgePacketCounts[0];if(packetFresh)++qaAgePacketCounts[1];++qaAgePacketCounts[packetValid?3:2];}
                }else delayed=qaAgeGain.tick(unsigned(voiceSlot),uint64_t(v.age),qaAggregate.frame,input);''')
])
edit(t,[('        std::printf("QA_PITCH_MODE,','''        std::printf("QA_AGE_PACKET_MODE,%d,%d\\n",scenario,int(p->qaAgePacketForTesting()));
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_AGE_PACKET_COUNTS,%d",scenario);
            for(auto n:p->qaAgePacketCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(n));
            std::printf("\\n");
        }
        std::printf("QA_PITCH_MODE,''')])
print("CI-only W shared source-age packet applied.")
