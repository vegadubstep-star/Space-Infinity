"""Keep exactly the old wide reference layout, new bounded 256-frame packet
slot with private per-note scratch, no large callback or worker stack tape.
"""
from pathlib import Path
p=Path('native-vst3/Source/PluginProcessor.cpp');s=p.read_text()
start=s.index('    struct WideTile {');end=s.index('    const auto noteTileLength=',start)
wide=s[start:end]
# Preserve reference exactly apart from a method that performs the same
# duplicate loop for common dispatch. Derive packet variant from prior code.
packet=wide.replace('struct WideTile','struct PacketTile').replace('WideTile(','PacketTile(').replace('sizeof(WideTile)','sizeof(PacketTile)').replace('alignof(WideTile)','alignof(PacketTile)').replace('wideCapacity','256')
packet=packet.replace('const std::optional<OwnedPacketStep> packetStep;','const OwnedPacketStep packetStep;')
packet=packet.replace('const std::optional<OwnedPacketStep>& packet,bool island','const OwnedPacketStep& packet,bool island')
packet=packet.replace('        OwnedNote duplicate{};','''        std::array<std::array<OwnedAgePacket,256>,24> ageTapes{};
        std::array<OwnedAgePacket,256> duplicateAges{};
        OwnedNote duplicate{};''')
packet=packet.replace('std::array<NoteTileResult,256>& out,const padowned0928::Status* status)',
                      'std::array<NoteTileResult,256>& out,std::array<OwnedAgePacket,256>& age,const padowned0928::Status* status)')
packet=packet.replace('            if(packetStep&&length<=256){','            if(length<=256){')
packet=packet.replace('                std::array<OwnedAgePacket,256> age{};','                for(int j=0;j<length;++j)age[size_t(j)]=OwnedAgePacket{};')
packet=packet.replace('(*packetStep)(', 'packetStep(')
packet=packet.replace('renderNote(notes[k],indices[k],output[k],status);','renderNote(notes[k],indices[k],output[k],ageTapes[k],status);')
packet=packet.replace('        void execute(size_t k,const padowned0928::Status* status) noexcept {','''        void renderDuplicate(size_t owner) noexcept {
            for(int j=0;j<length;++j)duplicateOutput[size_t(j)]=NoteTileResult{};
            renderNote(duplicate,owner,duplicateOutput,duplicateAges,nullptr);
        }
        void execute(size_t k,const padowned0928::Status* status) noexcept {''')
assert 'std::array<OwnedAgePacket,256> age{}' not in packet
# Exact previous original wide layout (same source, same original output
# arrays, same publications and result merge order).
wide='''    struct WideTile {
        const OwnedStep step;
        std::array<std::optional<NoteTileFrame>,wideCapacity> frames;
        std::array<OwnedNote,24> notes{};
        std::array<size_t,24> indices{};
        std::array<std::array<NoteTileResult,wideCapacity>,24> output{};
        std::array<std::array<NoteTileResult,24>,wideCapacity> ordered{};
        OwnedNote duplicate{};
        std::array<NoteTileResult,wideCapacity> duplicateOutput{};
        const int length;
        WideTile(const OwnedStep& source,int n) noexcept:step(source),length(n){}
        void renderDuplicate(size_t owner) noexcept {
            for(int j=0;j<length;++j){duplicateOutput[size_t(j)]=NoteTileResult{};step(*frames[size_t(j)],owner,duplicate,duplicateOutput[size_t(j)]);}
            duplicate.complete=true;
        }
        void execute(size_t k,const padowned0928::Status* status) noexcept {
            auto& d=notes[k];
            for(int j=0;j<length;++j){
                if(status&&status->load(std::memory_order_acquire)!=padowned0928::running)return;
                step(*frames[size_t(j)],indices[k],d,output[k][size_t(j)]);
            }
            d.complete=true;
        }
    };
    static_assert(sizeof(WideTile)<=padwide0928::capacity&&alignof(WideTile)<=64);
'''
# Added packet count/audit fields in OwnedNote are the sole reference
# payload difference; normal reference never reads/writes packet fields.
s=s[:start]+wide+packet+s[end:]
a='''            std::optional<OwnedPacketStep> packetStep;
            if(packetEligible)packetStep.emplace(makeOwnedPacketStep());
            auto& tile=slot->construct<WideTile>(step,n,packetStep,diagnosticPadIsland);
            size_t released=0;'''
b='''            // The original wide reference remains unchanged. Candidate
            // uses a smaller exact data footprint and scratch in the owned
            // publication, not on the callback/worker stacks.
            auto renderWindow=[&](auto& tile){
            size_t released=0;'''
assert s.count(a)==1;s=s.replace(a,b)
a='''                        for(int j=0;j<n;++j)tile.duplicateOutput[size_t(j)]=NoteTileResult{};
                        tile.renderNote(d,owner,tile.duplicateOutput,nullptr);'''
assert s.count(a)==1;s=s.replace(a,'                        tile.renderDuplicate(owner);')
assert s.count('padWideCounts[6]=sizeof(WideTile);')==1;s=s.replace('padWideCounts[6]=sizeof(WideTile);','padWideCounts[6]=sizeof(tile);')
a='''            s+=n-1;continue;
        }
        if(const int n=noteTileLength(s);'''
b='''            };
            if(packetEligible){
                auto& tile=slot->construct<PacketTile>(step,n,makeOwnedPacketStep(),diagnosticPadIsland);
                renderWindow(tile);
            }else{
                auto& tile=slot->construct<WideTile>(step,n);
                renderWindow(tile);
            }
            s+=n-1;continue;
        }
        if(const int n=noteTileLength(s);'''
assert s.count(a)==1;s=s.replace(a,b)
p.write_text(s)
print('Packet candidate private per-note age scratch inside bounded owned publication, original wide reference retained')
