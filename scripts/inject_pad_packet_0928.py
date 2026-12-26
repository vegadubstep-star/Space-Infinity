"""CI only: chronological age-control and source packet split. Existing
mode255 is retained verbatim. No extra latency: only an originally qualified
independent-note tile, before further MIDI, with private state and ordered sum.
"""
from pathlib import Path
root=Path('native-vst3')
def replace(name,a,b):
    p=root/name;s=p.read_text();assert s.count(a)==1,(name,a,s.count(a));p.write_text(s.replace(a,b))
h='Source/PluginProcessor.h';cpp='Source/PluginProcessor.cpp';test='Tests/PadStackQuick0928.h'
replace(h,'bool diagnosticPadWide=false,diagnosticPadWake=false;','bool diagnosticPadWide=false,diagnosticPadWake=false,diagnosticPadPacket=false,diagnosticPadIsland=false;\n    std::array<uint64_t,8> padPacketCounts{};')
replace(h,'    void usePadWideForTesting(bool wide,bool wake) noexcept','    void usePadPacketForTesting(bool packet,bool island) noexcept {diagnosticPadPacket=packet;diagnosticPadIsland=island;padPacketCounts={};}\n    auto padPacketCountsForTesting() const noexcept {return padPacketCounts;}\n    void usePadWideForTesting(bool wide,bool wake) noexcept')
# Add owned per-job packet counts, committed only from the accepted result.
replace(cpp,'        uint64_t kernelFrames=0,kernelTaps=0;\n        std::array<NoteTileResult,64> result{};',
        '        uint64_t kernelFrames=0,kernelTaps=0;\n        std::array<uint64_t,8> packetCounts{};\n        std::array<NoteTileResult,64> result{};')
p=root/cpp;s=p.read_text();start=s.index('    const auto makeOwnedStep=[&](){');end=s.index('    // Copy exact per-slot side banks',start)
old=s[start:end]
assert old.count('            const auto stack=[&](')==1
# Common outer context is immutable and identical to the already qualified
# owned route. Prefix advances only note age/controls/sub/foundation.
head,prefix=old.split('        do {\n',1)
pre,tail=prefix.split('            const auto stack=[&](',1)
tail='            const auto stack=[&]('+tail
# Pull pure original wave/warp reader definitions into the consume branch.
readstart=pre.index('            const auto readWave=')
readend=pre.index('            float subModulator=',readstart)
readers=pre[readstart:readend]
# scan A/B are age-dependent; keep the original scan expressions in prepare.
scanner=readers[readers.index('            const float scanA='):readers.index('            const auto readWarp=')]
readers=readers.replace(scanner,'')
assert 'const auto readWarp=' in readers
# Pull pure noise gain expression from after source mix into prepare; all
# dependencies are current envelope, captured per-age LFO and constants.
noiseline='            const float voiceNoise=sharedNoise?commonNoise:juce::jlimit(0.0f,1.0f,levelForVoice(0,live[3])+.5f*movingModulation[11]);\n'
assert tail.count(noiseline)==1
tail=tail.replace(noiseline,'')
# Current v.env/v.subEnvelope are *not* the last age of the tape. Filter mode
# 0 only; retain the exact original downstream reads of the packet age.
tail=tail.replace('v.env','packet.env').replace('v.subEnvelope','packet.subEnvelope')
# The only obsolete closing scope corresponds to the source-synth prefix's
# if(tileVoiceSource==0||sampleLayer). Source-synth is always true here.
marker='            }\n            if(tileVoiceSource==0&&melt>0'
assert tail.count(marker)==1
tail=tail.replace(marker,'            if(tileVoiceSource==0&&melt>0')
# Explicit scalar fields; no pointers, no copies of Voice or output age.
df=['freq','driftA','driftB','voiceG']
ff=['rawSub','foundation','voiceSignature','voiceFc','voiceOnePole','voiceRes','voiceDetune',
    'voiceGain1','voiceGain2','voiceWidth1','voiceWidth2','filterEnv','layerGainA','layerGainB',
    'scanA','scanB','sourceA','sourceB','voiceSubLevel','voiceNoise']
packet='''    struct OwnedAgePacket {
        std::array<float,28> movingModulation{};
        std::array<float,2> drift{};
        double '''+','.join(x+'=0' for x in df)+''';
        float '''+','.join(x+'=0' for x in ff)+''';
        float env=0,subEnvelope=0;
        bool ready=false;
    };
'''
# Insert packet capture before leaving source preparation. Original raw
# oscillator sums always start from zero inside the deferred consume stage.
assign=''.join(f'            packet.{x}={x};\n' for x in df+ff)
assign+='''            packet.movingModulation=movingModulation;packet.drift=drift;
            packet.env=v.env;packet.subEnvelope=v.subEnvelope;packet.ready=true;
            } // synth source setup
            return;
'''
# voiceNoise is computed in age preparation scope (inside synth block, but
# levelForVoice and env/LFO above are still in scope).
pre+=noiseline+assign
# in consume branch use actual packet values, exact current context and state
aliases=''.join(f'            const auto {x}=packet.{x};\n' for x in df+ff)
aliases+='''            const auto& movingModulation=packet.movingModulation;
            const auto& drift=packet.drift;
            float raw=0.f,rawSide=0.f,bypass=0.f,bypassSide=0.f;
'''
# rawSub is modified at the source/noise/filter boundary so cannot be const
aliases=aliases.replace('const auto rawSub=','auto rawSub=')
# use original shared capture, explicit phase tag. On a prefix invariant
# failure, no packet ready; caller private job can restart exact fused.
head=head.replace('makeOwnedStep','makeOwnedPacketStep').replace('NoteTileResult& result) noexcept','NoteTileResult& result,OwnedAgePacket& packet,bool prepare) noexcept')
assert 'OwnedAgePacket& packet' in head
new=packet+head+'        if(prepare){\n        do {\n'+pre+'        } while(false);\n        return;\n        }\n        do {\n'+aliases+readers+tail
# Source/noise receipt and final filter/colour remain chronological.
s=s[:end]+new+s[end:]
p.write_text(s)
replace(cpp,'        for(size_t i=0;i<d.tables.size();++i)diagnosticPadTableCounts[i]+=d.tables[i];',
        '        for(size_t i=0;i<d.packetCounts.size();++i)padPacketCounts[i]+=d.packetCounts[i];\n        for(size_t i=0;i<d.tables.size();++i)diagnosticPadTableCounts[i]+=d.tables[i];')
replace(cpp,'    using OwnedStep=decltype(makeOwnedStep());','    using OwnedStep=decltype(makeOwnedStep());\n    using OwnedPacketStep=decltype(makeOwnedPacketStep());\n    static_assert(std::is_trivially_copyable_v<OwnedPacketStep>);')
# Wide job includes an immutable optional packet closure; memory allocated
# only in existing preallocated slot. Per executing job bounded stack local
# scratch: max 256 age packets (actual renderBlock chunks <=256 in this
# suite). Larger host chunks use original full-rate exact mode255.
replace(cpp,'    struct WideTile {\n        const OwnedStep step;',
        '    struct WideTile {\n        const OwnedStep step;\n        const std::optional<OwnedPacketStep> packetStep;')
replace(cpp,'        WideTile(const OwnedStep& source,int n) noexcept:step(source),length(n){}',
'''        WideTile(const OwnedStep& source,int n,const std::optional<OwnedPacketStep>& packet) noexcept:step(source),packetStep(packet),length(n){}
        template<class Out> void renderNote(OwnedNote& d,size_t owner,Out& out,const padowned0928::Status* status) noexcept {
            auto running=[&] {return !status||status->load(std::memory_order_acquire)==padowned0928::running;};
            if(packetStep&&length<=256){
                // A private, immutable-in-consume age tape. Canonical state
                // remains unchanged until the entire job has been accepted.
                std::array<OwnedAgePacket,256> age{};
                // Conservative guard already proves no retirement; backup
                // handles unexpected failure without any omitted sample.
                const OwnedNote initial=d;
                bool valid=true;
                for(int j=0;j<length;++j){
                    if(!running())return;
                    (*packetStep)(*frames[size_t(j)],owner,d,out[size_t(j)],age[size_t(j)],true);
                    if(!age[size_t(j)].ready){valid=false;break;}
                }
                if(valid){
                    for(int j=0;j<length;++j){
                        if(!running())return;
                        (*packetStep)(*frames[size_t(j)],owner,d,out[size_t(j)],age[size_t(j)],false);
                    }
                    d.packetCounts[0]++;d.packetCounts[1]+=uint64_t(length);
                    d.complete=true;return;
                }
                d=initial;
                for(int j=0;j<length;++j)out[size_t(j)]=NoteTileResult{};
                ++d.packetCounts[2];
            }
            for(int j=0;j<length;++j){
                if(!running())return;
                step(*frames[size_t(j)],owner,d,out[size_t(j)]);
            }
            d.complete=true;
        }''')
# C++17 local class cannot declare member template: use the exact wide
# array type (both original and duplicate are same shape).
replace(cpp,'        template<class Out> void renderNote(OwnedNote& d,size_t owner,Out& out,',
        '        void renderNote(OwnedNote& d,size_t owner,std::array<NoteTileResult,wideCapacity>& out,')
replace(cpp,'''            auto& d=notes[k];
            for(int j=0;j<length;++j){
                if(status&&status->load(std::memory_order_acquire)!=padowned0928::running)return;
                step(*frames[size_t(j)],indices[k],d,output[k][size_t(j)]);
            }
            d.complete=true;''','''            renderNote(notes[k],indices[k],output[k],status);''')
replace(cpp,'            auto& tile=slot->construct<WideTile>(step,n);','''            // No future main oscillator phase reads: PM/FM routes stay
            // original. Same real filter mode0, no other topology changes.
            const bool packetEligible=diagnosticPadPacket&&filterMode==0&&
                warp1!=1&&warp1!=4&&warp2!=1&&warp2!=4&&n<=256;
            std::optional<OwnedPacketStep> packetStep;
            if(packetEligible)packetStep.emplace(makeOwnedPacketStep());
            auto& tile=slot->construct<WideTile>(step,n,packetStep);''')
replace(cpp,'''                        for(int j=0;j<n;++j){tile.duplicateOutput[size_t(j)]=NoteTileResult{};step(*tile.frames[size_t(j)],owner,d,tile.duplicateOutput[size_t(j)]);}
                        d.complete=true;commitOwned(d,owner,n,tile.ordered,tile.duplicateOutput);''',
'''                        for(int j=0;j<n;++j)tile.duplicateOutput[size_t(j)]=NoteTileResult{};
                        tile.renderNote(d,owner,tile.duplicateOutput,nullptr);
                        commitOwned(d,owner,n,tile.ordered,tile.duplicateOutput);''')
replace(test,'if(mode!=63&&mode!=127&&mode!=255)throw std::runtime_error("pad wide mode");','if(mode!=255&&mode!=511&&mode!=1023)throw std::runtime_error("pad packet mode");')
replace(test,'        p->usePadWideForTesting((mode&64)!=0,(mode&128)!=0);','        p->usePadWideForTesting((mode&64)!=0,(mode&128)!=0);\n        p->usePadPacketForTesting((mode&256)!=0,(mode&512)!=0);')
replace(test,'worker_cpu_100ns\\n','worker_cpu_100ns,packet_jobs,packet_samples,packet_restarts,source_jobs,source_evaluated,source_interpolated,source_full_samples,source_rejected\\n')
replace(test,"for(auto x:p->padWakeCountsForTesting())sum<<','<<x;sum<<'\\n';","for(auto x:p->padWakeCountsForTesting())sum<<','<<x;for(auto x:p->padPacketCountsForTesting())sum<<','<<x;sum<<'\\n';")
print('Injected original 4x deferred age packets; actual native parity pending')
