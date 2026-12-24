"""Only after clean-warp and continuity research injections. No production changes."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=root/"native-vst3/Source/PluginProcessor.cpp"
hdr=root/"native-vst3/Source/PluginProcessor.h"
test=root/"native-vst3/Tests/RealtimeStress0928.h"
wh=root/"native-vst3/Source/WarpProbe.h"
wc=root/"native-vst3/Source/WarpProbe.cpp"
def once(s,a,b):
 assert s.count(a)==1,(s.count(a),a)
 return s.replace(a,b,1)
s=hdr.read_text()
s=once(s,'    bool qaWarpControlEnabled=false;','    bool qaWarpControlEnabled=false,qaFineDependencies=false;')
hdr.write_text(s)
s=wh.read_text()
s=once(s,'namespace warpprobe {','''namespace warpprobe {
// Per callback, per voice/oscillator packet. Caller proves exact geometry
// and ratio-ramp invariance. No extra buffer, phase change or heap work.
struct alignas(32) Packet {
    double rate=-1.,detune=0.;
    alignas(32) double step[16],extent[16],inverse[16];
};''')
s=once(s,'float&,float&) noexcept;','float&,float&,Packet* packet=nullptr) noexcept;')
wh.write_text(s)
s=wc.read_text()
s=once(s,'static unsigned long long scalarCalls[2]{},vectorCalls[2]{};','static unsigned long long scalarCalls[2]{},vectorCalls[2]{},packetHits=0,packetBuilds=0;')
s=once(s,'scalarCalls[0]=scalarCalls[1]=vectorCalls[0]=vectorCalls[1]=0;','scalarCalls[0]=scalarCalls[1]=vectorCalls[0]=vectorCalls[1]=packetHits=packetBuilds=0;')
s=once(s,'    if(count)std::printf("CLEAN_WARP_OPT_SELECTED,%d\\n",int(optimized));','''    if(count)std::printf("CLEAN_WARP_PACKET_COUNTS,%d,%llu,%llu\\n",scenario,packetHits,packetBuilds);
    if(count)std::printf("CLEAN_WARP_OPT_SELECTED,%d\\n",int(optimized));''')
s=once(s,'float&mid,float&side) noexcept {','float&mid,float&side,Packet* packet) noexcept {')
# Preserve old loop for fallback and compile-time separate packet fast path.
s=once(s,'    const auto shape=warpstudy::Shape::prepare(mode,amount);','''    const auto shape=warpstudy::Shape::prepare(mode,amount);
    if(optimized&&packet){
        const bool hit=packet->rate==rate&&packet->detune==detune;
        if(count){if(hit)++packetHits;else ++packetBuilds;}
        if(!hit){
            packet->rate=rate;packet->detune=detune;
            for(int i=0;i<16;i+=4){
                const auto step=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
                _mm256_store_pd(packet->step+i,step);
                _mm256_store_pd(packet->extent+i,_mm256_mul_pd(step,_mm256_set1_pd(warpstudy::Ramp::radius)));
                _mm256_store_pd(packet->inverse+i,_mm256_div_pd(_mm256_set1_pd(warpstudy::Ramp::res),step));
            }
        }
        const auto& t=optTable();
        const auto one=_mm256_set1_pd(1.),split=_mm256_set1_pd(shape.split);
        const auto A=_mm256_set1_pd(shape.A),B=_mm256_set1_pd(shape.B),
                   AS=_mm256_set1_pd(shape.A*shape.split),AB=_mm256_set1_pd(shape.A-shape.B);
        for(int i=0;i<16;i+=4){
            const auto step=_mm256_load_pd(packet->step+i),ext=_mm256_load_pd(packet->extent+i),inv=_mm256_load_pd(packet->inverse+i);
            auto p=_mm256_add_pd(_mm256_loadu_pd(ph+i),step);
            p=_mm256_sub_pd(p,_mm256_and_pd(_mm256_cmp_pd(p,one,_CMP_GE_OQ),one));
            _mm256_storeu_pd(ph+i,p);
            auto q=_mm256_sub_pd(p,split);
            const auto lower=_mm256_cmp_pd(q,_mm256_setzero_pd(),_CMP_LT_OQ);
            const auto raw=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(AS,_mm256_mul_pd(B,q)),one),
                _mm256_sub_pd(_mm256_mul_pd(A,p),one),lower);
            q=_mm256_add_pd(q,_mm256_and_pd(lower,one));
            const auto a=warpopt::periodic(t,p,ext,inv),b=warpopt::periodic(t,q,ext,inv);
            const auto value=_mm_add_ps(_mm_sub_ps(_mm256_cvtpd_ps(raw),_mm_add_ps(a.edge,a.edge)),
                _mm_mul_ps(_mm256_cvtpd_ps(_mm256_mul_pd(AB,step)),_mm_sub_ps(a.ramp,b.ramp)));
            alignas(16) float x[4];_mm_store_ps(x,value);
            for(int k=0;k<4;++k){const float gain=level*w[i+k];mid+=x[k]*gain;side+=x[k]*gain*width*st[i+k];}
        }
        return;
    }''')
wc.write_text(s)
s=src.read_text()
s=once(s,'    qaWarpControlEnabled=std::getenv("INFINITY_QA_WARP_CONTROL_SLEW")!=nullptr;','''    qaWarpControlEnabled=std::getenv("INFINITY_QA_WARP_CONTROL_SLEW")!=nullptr;
    qaFineDependencies=std::getenv("INFINITY_QA_FINE_DEPENDENCIES")!=nullptr;''')
s=once(s,'    bool localAttackDependency=false,localCutoffDependency=false;','''    bool localAttackDependency=false,localCutoffDependency=false;
    bool localMixDependency=false,localResDependency=false,localNoiseDependency=false;
    std::array<bool,2> localWidthDependency{};
    const bool fineDependencies=legacyDependencies&&researchWarp&&qaFineDependencies;''')
s=once(s,'        else if(legacyDependencies&&dst==1)localCutoffDependency=true;','''        else if(legacyDependencies&&dst==1)localCutoffDependency=true;
        else if(fineDependencies&&dst==8)localMixDependency=true;
        else if(fineDependencies&&dst==10)localResDependency=true;
        else if(fineDependencies&&dst==11)localNoiseDependency=true;
        else if(fineDependencies&&(dst==12||dst==13))localWidthDependency[size_t(dst-12)]=true;''')
s=once(s,'    localCutoffDependency=localMotionOnly&&localCutoffDependency;','''    localCutoffDependency=localMotionOnly&&localCutoffDependency;
    localMixDependency=localMotionOnly&&localMixDependency;
    localResDependency=localMotionOnly&&localResDependency;
    localNoiseDependency=localMotionOnly&&localNoiseDependency;
    for(auto& width:localWidthDependency)width=localMotionOnly&&width;
    const std::array<bool,2> warpPacketStable{
        fineDependencies&&unisonRateRamps[0].settled(),
        fineDependencies&&unisonRateRamps[1].settled()};
    std::array<std::array<warpprobe::Packet,2>,std::tuple_size<decltype(voices)>::value> warpPackets;''')
s=once(s,'const bool sharedNoise=shareControls&&levelRouteCounts[0]==0;','const bool sharedNoise=shareControls&&!localNoiseDependency&&levelRouteCounts[0]==0;')
s=once(s,'const float voiceRes=!shareNoteControls?','const float voiceRes=(!shareNoteControls||localResDependency)?')
s=once(s,'const float baseMix=!shareNoteControls?','const float baseMix=(!shareNoteControls||localMixDependency)?')
s=once(s,'const auto bodyMix=shareNoteControls&&transitionAmount==0?','const auto bodyMix=shareNoteControls&&!localMixDependency&&transitionAmount==0?')
s=once(s,'const float voiceWidth1=!shareNoteControls?','const float voiceWidth1=(!shareNoteControls||localWidthDependency[0])?')
s=once(s,'const float voiceWidth2=!shareNoteControls?','const float voiceWidth2=(!shareNoteControls||localWidthDependency[1])?')
s=once(s,'rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);','''rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide,
                        warpPacketStable[oscIndex]&&detuneOffset==0.?&warpPackets[voiceSlot][oscIndex]:nullptr);''')
src.write_text(s)
s=test.read_text()
s=once(s,'||scenario==46||scenario==47;','||scenario==46||scenario==47||scenario==48||scenario==49;')
s=once(s,'if(scenario==44||scenario==45||scenario==46||scenario==47){','if(scenario==44||scenario==45||scenario==46||scenario==47||scenario==48||scenario==49){')
s=once(s,'if((scenario==44||scenario==46||scenario==47)&&std::getenv','if((scenario==44||scenario==46||scenario==47||scenario==48||scenario==49)&&std::getenv')
s=once(s,'                if(scenario==47){','                if(scenario==47||scenario==48||scenario==49){')
s=once(s,'                    set("modRoute5_0",8);set("modDepth5_0",.14f);','''                    set("modRoute5_0",8);set("modDepth5_0",.14f);
                    if(scenario>=48){
                        set("modRoute5_1",12);set("modDepth5_1",.14f);
                        set("modRoute5_2",13);set("modDepth5_2",.17f);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Enabled"),1);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Mode"),1);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Mono"),0);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Sync"),0);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Speed"),.31f);
                        set("modRoute6_0",10);set("modDepth6_0",.14f);
                        set("modRoute6_1",11);set("modDepth6_1",.09f);
                        // Sustain is deliberately not supported by this proof.
                        if(scenario==49){set("modRoute6_2",16);set("modDepth6_2",.13f);}
                    }''')
s=once(s,'if((scenario==44||scenario==45||scenario==47)&&i%4==0){','if((scenario==44||scenario==45||scenario==47||scenario==48||scenario==49)&&i%4==0){')
s=once(s,'||scenario==46||scenario==47)&&(peakActive','||scenario==46||scenario==47||scenario==48||scenario==49)&&(peakActive')
s=once(s,'            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,47,0,.75f,true);','''            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,47,0,.75f,true);
        if(rateMultiplier==1&&std::getenv("INFINITY_QA_WARP_PARTIAL_SUITE"))for(int scenario:{48,49})
            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,scenario,0,.75f,true);''')
test.write_text(s)
print("Exact fine dependency and phase packet anchors verified.")
