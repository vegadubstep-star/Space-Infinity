#pragma once
// Diagnostic-only workload census. No timing claims. Never include in release
// source or enable in the primary ABBA callback timing build.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <ostream>
namespace infinity::rtcoverage {
struct Osc {
    uint64_t calls=0,phaseOnly=0,represented=0,weighted=0,nominalRetained=0;
    uint64_t full16=0,sparse=0,packet=0;
    std::array<uint64_t,129> widths{};
};
struct Frame {
    unsigned active=0,released=0,synth=0,retired=0;
    std::array<unsigned,2> weighted{},full16{};
};
struct Session {
    std::array<Osc,2> osc{};
    Frame frame{};
    uint64_t frames=0,specialized=0,activeNoteFrames=0,releasedNoteFrames=0,
        synthNoteFrames=0,retireFrames=0,full1=0,full4=0,full8=0,full16=0,full24=0,full24release16=0;
    unsigned peakActive=0,peakReleased=0,peakSynth=0,peakTotalWeighted=0;
    std::array<unsigned,2> peakWeighted{};
    bool enabled=false;
};
inline thread_local Session session;
inline void reset() noexcept {session={};session.enabled=true;}
inline void beginFrame(bool specialized) noexcept {
    if(!session.enabled)return;
    session.frame={};++session.frames;
    if(specialized)++session.specialized;
}
inline void enteredNote(bool active,bool released,bool retiring,bool synth) noexcept {
    if(!session.enabled)return;
    if(retiring){++session.frame.retired;return;}
    if(active){++session.frame.active;if(synth)++session.frame.synth;if(released)++session.frame.released;}
}
inline void phaseOnly(unsigned oscillator) noexcept {
    if(!session.enabled)return;
    auto& x=session.osc[oscillator];++x.calls;++x.phaseOnly;
}
// The geometry at the actual render dispatch is authoritative. 'weighted'
// is the number of nonzero level * weight slots passed to the waveform
// path, not a count of instantaneous nonzero samples. A clean oscillator
// may suppress ultrasonic taps; nominalRetained uses the unwarped nominal
// increment, NOT the FM/warp derived bandwidth. Sparse affine sums can
// represent all 16 phases without 16 wave evaluations each sample.
template<class Weights,class Rates,class Spread>
inline void stack(unsigned oscillator,int taps,float stackLevel,const Weights& weights,
        double rate,const Rates& ratios,double detuneOffset,const Spread& spread,
        bool clean,bool sparse,bool packet) noexcept {
    if(!session.enabled)return;
    auto& x=session.osc[oscillator];++x.calls;
    x.represented+=uint64_t(taps);
    if(taps>=0&&taps<=128)++x.widths[unsigned(taps)];
    unsigned weighted=0,below=0;
    for(int tap=0;tap<taps;++tap){
        const float level=stackLevel*weights[std::size_t(tap)];
        if(level==0.f)continue;
        ++weighted;
        const double increment=rate*ratios[std::size_t(tap)]*(detuneOffset==0.?1.:1.+detuneOffset*spread[std::size_t(tap)]);
        if(!clean||std::abs(increment)<.5)++below;
    }
    x.weighted+=weighted;x.nominalRetained+=below;
    session.frame.weighted[oscillator]+=weighted;
    if(taps==16&&weighted==16&&below==16){++x.full16;++session.frame.full16[oscillator];}
    if(sparse)++x.sparse;
    if(packet)++x.packet;
}
inline void endFrame() noexcept {
    if(!session.enabled)return;
    auto& c=session;const auto& f=c.frame;
    c.activeNoteFrames+=f.active;c.releasedNoteFrames+=f.released;
    c.synthNoteFrames+=f.synth;c.retireFrames+=f.retired;
    c.peakActive=std::max(c.peakActive,f.active);c.peakReleased=std::max(c.peakReleased,f.released);
    c.peakSynth=std::max(c.peakSynth,f.synth);
    for(unsigned osc=0;osc<2;++osc)c.peakWeighted[osc]=std::max(c.peakWeighted[osc],f.weighted[osc]);
    c.peakTotalWeighted=std::max(c.peakTotalWeighted,f.weighted[0]+f.weighted[1]);
    const auto allFull=[&](unsigned n){return f.active==n&&f.synth==n&&f.full16[0]==n&&f.full16[1]==n;};
    if(allFull(1))++c.full1;
    if(allFull(4))++c.full4;
    if(allFull(8))++c.full8;
    if(allFull(16))++c.full16;
    if(allFull(24)){
        ++c.full24;if(f.released>=16)++c.full24release16;
    }
}
inline void write(std::ostream& out,int rate,int block,int taps,int notes,int scenario,
                  int requestedWave,int source,int waveA,int waveB,int hostFrames,float detune) {
    auto& c=session;c.enabled=false;
    out<<rate<<','<<block<<','<<taps<<','<<notes<<','<<scenario<<','<<requestedWave<<','<<source<<','<<waveA<<','<<waveB<<','<<hostFrames<<','<<detune
       <<','<<c.frames<<','<<c.specialized<<','<<c.activeNoteFrames<<','<<c.releasedNoteFrames<<','<<c.synthNoteFrames<<','<<c.retireFrames
       <<','<<c.peakActive<<','<<c.peakReleased<<','<<c.peakSynth<<','<<c.peakTotalWeighted
       <<','<<c.full1<<','<<c.full4<<','<<c.full8<<','<<c.full16<<','<<c.full24<<','<<c.full24release16;
    for(unsigned j=0;j<2;++j){const auto& x=c.osc[j];
        out<<','<<x.calls<<','<<x.phaseOnly<<','<<x.represented<<','<<x.weighted<<','<<x.nominalRetained
           <<','<<x.full16<<','<<x.sparse<<','<<x.packet<<','<<c.peakWeighted[j]<<','<<x.widths[16];
    }
    out<<'\n';out.flush();
}
inline void header(std::ostream& out){
    out<<"rate,block,requested_taps,triggered_notes,scenario,requested_wave,source,wave_A,wave_B,host_frames,detune,internal_frames,specialized_frames,active_note_frames,released_note_frames,synth_note_frames,retirement_frames,peak_active,peak_released,peak_synth,peak_weighted_both,full_1x16x2_frames,full_4x16x2_frames,full_8x16x2_frames,full_16x16x2_frames,full_24x16x2_frames,full_24x16x2_release16_frames";
    for(char o:{'A','B'})for(const char* k:{"calls","phase_only","represented","weighted","nominal_not_suppressed","full16_calls","sparse_calls","packet_calls","peak_weighted","geometry16_calls"})out<<','<<o<<'_'<<k;
    out<<'\n';
}
}
