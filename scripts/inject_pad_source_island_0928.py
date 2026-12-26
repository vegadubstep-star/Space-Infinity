"""Research only. Exact source contributions, then selective centered 2x
physical6/8 value reconstruction, with every original 4x phase advance,
per-age gain/width, ordered per-tap accumulation and exact unsupported routes.
Must qualify against actual processor and isolated tap audit; not a release.
"""
from pathlib import Path
root=Path('native-vst3')
def replace(name,a,b):
    p=root/name;s=p.read_text();assert s.count(a)==1,(name,a,s.count(a));p.write_text(s.replace(a,b))
h='Source/PluginProcessor.h';cpp='Source/PluginProcessor.cpp';test='Tests/PadStackQuick0928.h'
# Clone the exact original adjacent-table evaluator in the same AVX2 TU and
# preserve original rounding and gather selection. Only expose the unweighted
# values and delay their original ordered accumulation to the consume stage.
p=root/'Source/AdjacentTable16.cpp';s=p.read_text()
start=s.index('#if defined(_MSC_VER)\n__declspec(noinline)')
end=s.rindex('\n}\n#endif')
original=s[start:end]
assert original.count('void renderAdjacentTable16(')==1
copy=original.replace('void renderAdjacentTable16(','void preparePadAdjacent16(')
copy=copy.replace('const float* weights,const float* stereo,double pitch,double baseLod,bool allTopMip,\n                     const BuiltinFrameRead& frame,float level,float width,float& raw,float& rawSide)',
                  'double pitch,double baseLod,bool allTopMip,const BuiltinFrameRead& frame,float* values)')
copy=copy.replace('const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),fm=','const auto fm=')
a=copy.index('        const auto gains=')
b=copy.index('\n    }',a)
copy=copy[:a]+'        _mm256_storeu_ps(values+i,value);'+copy[b:]
assert 'const float* weights' not in copy and 'rawSide' not in copy
extra=r'''
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void advancePadAdjacent16(double* phases,const double* rates,double pitch) noexcept {
    const auto one=_mm256_set1_pd(1.),p=_mm256_set1_pd(pitch);
    for(int i=0;i<16;i+=4){
        const auto step=_mm256_mul_pd(p,_mm256_loadu_pd(rates+i));
        auto x=_mm256_add_pd(_mm256_load_pd(phases+i),step);
        x=_mm256_sub_pd(x,_mm256_and_pd(_mm256_cmp_pd(x,one,_CMP_GE_OQ),one));
        _mm256_store_pd(phases+i,x);
    }
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void mixPadAdjacent16(const float* values,const float* weights,const float* stereo,
                     float level,float width,float& raw,float& rawSide) noexcept {
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width);
    for(int i=0;i<16;i+=8){
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i));
        const auto mid=_mm256_mul_ps(_mm256_loadu_ps(values+i),gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],t[8];_mm256_store_ps(m,mid);_mm256_store_ps(t,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)rawSide+=t[j];
    }
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void reconstructPadAdjacent16(float* values,const float* const* left,const float* const* right) noexcept {
    // Same centered halfband coefficients as the archived standalone
    // source-window study. Interpolate the value of *each independent tap*,
    // never a coherent sum, then use exact age gain and ordered stereo mix.
    constexpr float coefficients[16]={0.633034777987f,-0.201671938432f,0.110473420963f,-0.068748813062f,0.0443841379334f,-0.0286517655224f,0.0181246322513f,-0.0110798077053f,0.00646904514538f,-0.00356490738337f,0.00182892417774f,-0.000857917087101f,0.000358490102512f,-0.000127790912235f,3.5780950687e-05f,-6.26940563414e-06f};
    auto a=_mm256_setzero_ps(),b=a;
    for(int i=0;i<16;++i){
        const auto c=_mm256_set1_ps(coefficients[i]);
        a=_mm256_add_ps(a,_mm256_mul_ps(c,_mm256_add_ps(_mm256_loadu_ps(left[i]),_mm256_loadu_ps(right[i]))));
        b=_mm256_add_ps(b,_mm256_mul_ps(c,_mm256_add_ps(_mm256_loadu_ps(left[i]+8),_mm256_loadu_ps(right[i]+8))));
    }
    _mm256_storeu_ps(values,a);_mm256_storeu_ps(values+8,b);
}
'''
p.write_text(s[:end]+'\n'+copy+'\n'+extra+s[end:])
replace('Source/AdjacentTable16.h','#endif\n}', '''void preparePadAdjacent16(double*,const double*,const double*,double,double,bool,const BuiltinFrameRead&,float*) noexcept;
void advancePadAdjacent16(double*,const double*,double) noexcept;
void mixPadAdjacent16(const float*,const float*,const float*,float,float,float&,float&) noexcept;
void reconstructPadAdjacent16(float*,const float* const*,const float* const*) noexcept;
#endif
}''')
replace(h,'std::array<uint64_t,8> padPacketCounts{};','std::array<uint64_t,8> padPacketCounts{};\n    std::array<double,3> padPacketSourceAudit{};')
replace(h,'diagnosticPadIsland=island;padPacketCounts={};','diagnosticPadIsland=island;padPacketCounts={};padPacketSourceAudit={};')
replace(h,'    auto padPacketCountsForTesting() const noexcept {return padPacketCounts;}','    auto padPacketCountsForTesting() const noexcept {return padPacketCounts;}\n    auto padPacketSourceAuditForTesting() const noexcept {return padPacketSourceAudit;}')
replace(cpp,'        std::array<uint64_t,8> packetCounts{};','        std::array<uint64_t,8> packetCounts{};\n        std::array<double,3> packetSourceAudit{};')
replace(cpp,'    struct OwnedAgePacket {\n        std::array<float,28> movingModulation{};',
'''    struct OwnedAgePacket {
        struct Source {
            double rate=0;
            float level=0,width=0,scan=0,amount=0,priorSpread=0;
            bool eligible=false,lowerEligible=false,ready=false,audit=false;
            std::array<float,16> values{},reference{};
        };
        std::array<Source,2> source{};
        std::array<float,28> movingModulation{};''')
replace(cpp,'OwnedAgePacket& packet,bool prepare) noexcept','OwnedAgePacket& packet,int stage,int sourceIndex) noexcept')
# Insert source stage before prefix preparation. It performs original
# cache update per age and exact phase advance, even when lookup omitted.
replace(cpp,'        if(prepare){\n        do {','''        if(stage>=2){
            const auto index=size_t(sourceIndex);
            auto& p=packet.source[index];
            auto& phaseBank=index==0?v.phaseA:v.phaseB;
            const int shape=index==0?wave:secondWave;
            const auto& ramp=unisonRateRamps[index];
            const bool allTopMip=std::abs(p.rate)<ramp.topMipRateLimit();
            double baseLod=0.;
            if(!allTopMip){
                if(p.rate!=v.cachedLodRate[index]){
                    v.cachedLodRate[index]=p.rate;
                    v.cachedBaseLod[index]=std::log2(std::max(1.e-30,std::abs(p.rate)*1024));
                }
                baseLod=v.cachedBaseLod[index];
            }
            if(stage==2||diagnosticCountPadTables){
                const auto f=physicalWaveBankForPadProbe().frameRead(shape,p.scan);
                const infinity::BuiltinFrameRead band{f.first,f.second,f.blend};
                infinity::preparePadAdjacent16(phaseBank.data(),ramp.rates.data(),ramp.logarithms.data(),
                    p.rate,baseLod,allTopMip,band,stage==2?p.values.data():p.reference.data());
                p.audit=stage==3;
            }else infinity::advancePadAdjacent16(phaseBank.data(),ramp.rates.data(),p.rate);
            // Exact original rememberWarp for this unwarped oscillator.
            v.priorWarpMod[index]=0.f;v.priorWarpAmount[index]=p.amount;
            v.priorWarpSpread[index]=p.priorSpread;v.priorWarpMode[index]=0;
            if(diagnosticCountPadTables)++diagnosticPadTableCounts[0];
            p.ready=true;
            return;
        }
        if(stage==1){
        do {''')
# eligibility exactly matches original physical_cached branch, with a
# narrower family restriction (6/8), and phase independence from other
# oscillator's warp enforced by outside guard. Lower guard merely limits
# research selection; it is NOT evidence of objective quality.
replace(cpp,'            packet.env=v.env;packet.subEnvelope=v.subEnvelope;packet.ready=true;',
'''            packet.env=v.env;packet.subEnvelope=v.subEnvelope;
            for(size_t o=0;o<2;++o){
                auto& a=packet.source[o];
                const auto& geometry=stackGeometry[o];
                const int shape=o==0?wave:secondWave,warp=o==0?warp1:warp2;
                const int count=o==0?unison1:unison2;
                const float gain=o==0?voiceGain1:voiceGain2;
                a.width=o==0?voiceWidth1:voiceWidth2;
                a.scan=o==0?scanA:scanB;
                a.rate=o==0?freq*tune1*driftA/sr:
                    freq*tune2*driftB*(1.0+(manualUnison?0:voiceDetune)+0.003*lfo*lfoDepth)/sr;
                a.amount=o==0?juce::jlimit(0.0f,1.0f,warpAmount1+.5f*movingModulation[26])*infinity::warpEnvelopeScale(warpEnvelope1,v.env,filterEnv,layerGainA,warpEnvDepthA):
                    juce::jlimit(0.0f,1.0f,warpAmount2+.5f*movingModulation[27])*infinity::warpEnvelopeScale(warpEnvelope2,v.env,filterEnv,layerGainB,warpEnvDepthB);
                a.priorSpread=manualUnison?warpSpread[o]:0.f;
                const float widthBalance=voiced&&count>1?(a.width==baseStackWidth[o]?baseStackWidthGain[o]:1/std::sqrt(1+a.width*a.width*geometry.spreadPower)):1.f;
                a.level=gain*widthBalance*stackInverseNorm[o];
                a.eligible=diagnosticPadTables&&cleanVco&&sharedUnison&&useAvx2Saw&&
                    (shape==6||shape==8)&&warp==0&&count>1&&geometry.total==16&&
                    (!manualUnison||wtSpread[o]==0.f)&&voiceDetune==smoothedDetune&&
                    std::isfinite(a.rate)&&a.rate>0.&&a.rate<511.*unisonRateRamps[o].topMipRateLimit()&&
                    std::isfinite(a.scan)&&std::isfinite(a.amount)&&a.width>0.f&&
                    a.level*stackMinWeight[o]>0.f;
                // Conservative positive rate bound; no claim this alone
                // makes interpolation transparent. Actual tap audit below.
                a.lowerEligible=a.eligible;
                if(a.lowerEligible)for(size_t tap=0;tap<16;++tap){
                    const double ratio=unisonRateRamps[o].rates[tap];
                    a.lowerEligible=a.lowerEligible&&ratio>0.&&a.rate*ratio<=.0022;
                }
            }
            packet.ready=true;''')
# Only in generated packet consumer; never modify the existing fused stack.
p=root/cpp;s=p.read_text();start=s.index('    const auto makeOwnedPacketStep=');end=s.index('    // Copy exact per-slot side banks',start)
seg=s[start:end];anchor='''                const auto oscIndex=size_t(oscillator);
                // Native-rate quality probe only'''
assert seg.count(anchor)==1
seg=seg.replace(anchor,'''                const auto oscIndex=size_t(oscillator);
                const auto& prepared=packet.source[oscIndex];
                if(prepared.ready){
                    const auto& geometry=stackGeometry[oscIndex];
                    infinity::mixPadAdjacent16(prepared.values.data(),geometry.weights.data(),
                        geometry.stereoSpread.data(),prepared.level,prepared.width,raw,rawSide);
                    return;
                }
                // Native-rate quality probe only''')
p.write_text(s[:start]+seg+s[end:])
replace(cpp,'        for(size_t i=0;i<d.packetCounts.size();++i)padPacketCounts[i]+=d.packetCounts[i];','''        for(size_t i=0;i<d.packetCounts.size();++i)padPacketCounts[i]+=d.packetCounts[i];
        for(size_t i=0;i<2;++i)padPacketSourceAudit[i]+=d.packetSourceAudit[i];
        padPacketSourceAudit[2]=std::max(padPacketSourceAudit[2],d.packetSourceAudit[2]);''')
# Wide tile owns all control packets, including reference qualification flag.
replace(cpp,'        const std::optional<OwnedPacketStep> packetStep;','        const std::optional<OwnedPacketStep> packetStep;\n        const bool sourceIsland;')
replace(cpp,'const std::optional<OwnedPacketStep>& packet) noexcept:step(source),packetStep(packet),length(n){}',
        'const std::optional<OwnedPacketStep>& packet,bool island) noexcept:step(source),packetStep(packet),sourceIsland(island),length(n){}')
replace(cpp,'out[size_t(j)],age[size_t(j)],true);','out[size_t(j)],age[size_t(j)],1,0);')
replace(cpp,'out[size_t(j)],age[size_t(j)],false);','out[size_t(j)],age[size_t(j)],0,0);')
replace(cpp,'''                if(valid){
                    for(int j=0;j<length;++j){''','''                if(valid){
                    // Only select an oscillator if *all* age recipes satisfy
                    // the exact route guard. No partial state transitions.
                    for(int osc=0;osc<2;++osc){
                        const size_t i=size_t(osc);
                        bool eligible=true,lower=sourceIsland&&length>=64;
                        for(int j=0;j<length;++j){
                            const auto& a=age[size_t(j)].source[i];
                            eligible=eligible&&a.eligible;lower=lower&&a.lowerEligible;
                            if(j>0)lower=lower&&std::abs(a.scan-age[size_t(j-1)].source[i].scan)<=.01f;
                        }
                        if(!eligible){++d.packetCounts[7];continue;}
                        ++d.packetCounts[3];d.packetCounts[6]+=uint64_t(length);
                        for(int j=0;j<length;++j){
                            if(!running())return;
                            const bool skip=lower&&(j&1)&&j>=31&&j+31<length;
                            (*packetStep)(*frames[size_t(j)],owner,d,out[size_t(j)],age[size_t(j)],skip?3:2,osc);
                            ++d.packetCounts[skip?5:4];
                        }
                        if(lower)for(int j=31;j+31<length;j+=2){
                            if(!running())return;
                            const float* left[16];const float* right[16];
                            for(int k=0;k<16;++k){
                                const int delta=2*k+1;
                                left[k]=age[size_t(j-delta)].source[i].values.data();
                                right[k]=age[size_t(j+delta)].source[i].values.data();
                            }
                            auto& a=age[size_t(j)].source[i];
                            infinity::reconstructPadAdjacent16(a.values.data(),left,right);
                            if(a.audit)for(int k=0;k<16;++k){
                                const double x=a.reference[size_t(k)],e=double(a.values[size_t(k)])-x;
                                d.packetSourceAudit[0]+=e*e;d.packetSourceAudit[1]+=x*x;
                                d.packetSourceAudit[2]=std::max(d.packetSourceAudit[2],std::abs(e));
                            }
                        }
                    }
                    for(int j=0;j<length;++j){''')
replace(cpp,'slot->construct<WideTile>(step,n,packetStep);','slot->construct<WideTile>(step,n,packetStep,diagnosticPadIsland);')
# Exact uncompressed host float for quality comparison, written off callback.
replace(test,'worker_cpu_100ns,packet_jobs,packet_samples,packet_restarts,source_jobs,source_evaluated,source_interpolated,source_full_samples,source_rejected\\n',
        'worker_cpu_100ns,packet_jobs,packet_samples,packet_restarts,source_jobs,source_evaluated,source_interpolated,source_full_samples,source_rejected,source_error_power,source_ref_power,source_max_error\\n')
replace(test,"for(auto x:p->padPacketCountsForTesting())sum<<','<<x;sum<<'\\n';","for(auto x:p->padPacketCountsForTesting())sum<<','<<x;for(auto x:p->padPacketSourceAuditForTesting())sum<<','<<x;sum<<'\\n';")
replace(test,'        if(peakActive!=24||peakReleased<16||full<10',
        '''        if(!out.getChildFile(basename+"-host.f32").replaceWithData(hostPCM.data(),hostPCM.size()*sizeof(float)))throw std::runtime_error("raw host float write");
        if(peakActive!=24||peakReleased<16||full<10''')
print('Injected separately qualified full-rate tap packet and selective 2x value reconstruction only for physical6/8; native and actual quality unknown')
