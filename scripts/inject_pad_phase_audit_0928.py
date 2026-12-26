from pathlib import Path
root=Path('native-vst3')
def replace(name,a,b):
 p=root/name;s=p.read_text();assert s.count(a)==1,(name,a,s.count(a));p.write_text(s.replace(a,b))
replace('Source/PluginProcessor.h','    auto padPacketSourceAuditForTesting() const noexcept {return padPacketSourceAudit;}','''    auto padPacketSourceAuditForTesting() const noexcept {return padPacketSourceAudit;}
    uint64_t padPhaseControlHashForTesting(uint64_t hash) const noexcept {
        // Numeric scalar representations only; no object padding or pointer
        // hashing. Called after processBlock outside callback timing.
        auto fold=[&](const auto& x){
            const auto* bytes=reinterpret_cast<const unsigned char*>(&x);
            for(size_t i=0;i<sizeof(x);++i){hash^=uint64_t(bytes[i]);hash*=1099511628211ull;}
        };
        for(const auto& v:voices){
            fold(v.active);fold(v.released);fold(v.age);fold(v.note);
            fold(v.env);fold(v.subEnvelope);fold(v.pitch);fold(v.noteSeconds);
            fold(v.subPhase);fold(v.weightPhase);fold(v.idleRateA);fold(v.idleRateB);
            for(size_t i=0;i<16;++i){fold(v.phaseA.lanes[i]);fold(v.phaseB.lanes[i]);}
        }
        return hash;
    }''')
replace('Tests/PadStackQuick0928.h','        int peakActive=0,peakReleased=0,misses=0,full=0,fullMiss=0;',
        '        int peakActive=0,peakReleased=0,misses=0,full=0,fullMiss=0;\n        uint64_t phaseControl=14695981039346656037ull;')
replace('Tests/PadStackQuick0928.h','            auto counts=p->activeVoiceCountsForTesting();auto geometry=p->padGeometryForTesting();',
        '            phaseControl=p->padPhaseControlHashForTesting(phaseControl);\n            auto counts=p->activeVoiceCountsForTesting();auto geometry=p->padGeometryForTesting();')
replace('Tests/PadStackQuick0928.h','        if(!out.getChildFile(basename+"-host.f32").replaceWithData',
        '        if(!out.getChildFile(basename+"-phase-control-hash.txt").replaceWithText(juce::String::toHexString(juce::int64(phaseControl))))throw std::runtime_error("phase control hash");\n        if(!out.getChildFile(basename+"-host.f32").replaceWithData')
print('Actual phase/control history hash and uncompressed host-float evidence outside timed callback')
