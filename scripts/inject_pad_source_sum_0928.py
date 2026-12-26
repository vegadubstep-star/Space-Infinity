"""Select faster actual scoped source island based on local paired trial:
reconstruct weighted stereo oscillator contribution, not sixteen separate
interpolants (the latter regressed). All 16 phases and age controls advance.
Every approximate sum may differ in rounding; exact packet remains separate.
"""
from pathlib import Path
root=Path('native-vst3')
p=root/'Source/PluginProcessor.cpp';s=p.read_text()
def replace(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
replace('            bool eligible=false,lowerEligible=false,ready=false,audit=false;','            bool eligible=false,lowerEligible=false,ready=false,audit=false,aggregate=false;\n            float mid=0,side=0,refMid=0,refSide=0;')
replace('        if(stage>=2){','        if(stage>=2){')
# stage 2 exact per-tap, 3 retired experimental per-tap skip (not used),
# stage 4 exact source contribution for selected approximate oscillator,
# stage 5 omitted lookup with same exact phase advance and optional reference.
a='''            if(stage==2||diagnosticCountPadTables){
                const auto f=physicalWaveBankForPadProbe().frameRead(shape,p.scan);
                const infinity::BuiltinFrameRead band{f.first,f.second,f.blend};
                infinity::preparePadAdjacent16(phaseBank.data(),ramp.rates.data(),ramp.logarithms.data(),
                    p.rate,baseLod,allTopMip,band,stage==2?p.values.data():p.reference.data());
                p.audit=stage==3;
            }else infinity::advancePadAdjacent16(phaseBank.data(),ramp.rates.data(),p.rate);'''
b='''            if(stage==2||stage==4||diagnosticCountPadTables){
                const auto f=physicalWaveBankForPadProbe().frameRead(shape,p.scan);
                const infinity::BuiltinFrameRead band{f.first,f.second,f.blend};
                if(stage>=4){
                    const auto& geometry=stackGeometry[index];
                    float& mid=stage==4?p.mid:p.refMid;
                    float& side=stage==4?p.side:p.refSide;
                    infinity::renderAdjacentTable16(phaseBank.data(),ramp.rates.data(),ramp.logarithms.data(),
                        geometry.weights.data(),geometry.stereoSpread.data(),p.rate,baseLod,allTopMip,band,p.level,p.width,mid,side);
                }else infinity::preparePadAdjacent16(phaseBank.data(),ramp.rates.data(),ramp.logarithms.data(),
                    p.rate,baseLod,allTopMip,band,p.values.data());
                p.audit=stage==5;
            }else infinity::advancePadAdjacent16(phaseBank.data(),ramp.rates.data(),p.rate);
            p.aggregate=stage>=4;'''
replace(a,b)
replace('''                    infinity::mixPadAdjacent16(prepared.values.data(),geometry.weights.data(),
                        geometry.stereoSpread.data(),prepared.level,prepared.width,raw,rawSide);''','''                    if(prepared.aggregate){raw+=prepared.mid;rawSide+=prepared.side;}
                    else infinity::mixPadAdjacent16(prepared.values.data(),geometry.weights.data(),
                        geometry.stereoSpread.data(),prepared.level,prepared.width,raw,rawSide);''')
replace('age[size_t(j)],skip?3:2,osc);','age[size_t(j)],lower?(skip?5:4):2,osc);')
replace('''                            const float* left[16];const float* right[16];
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
                            }''','''                            // Per-oscillator sum at every evaluated age
                            // includes all original gains and stereo weights.
                            // Lower-rate candidate is intentionally not a bit
                            // null; the exact packet route above is mandatory.
                            constexpr float h[16]={0.633034777987f,-0.201671938432f,0.110473420963f,-0.068748813062f,0.0443841379334f,-0.0286517655224f,0.0181246322513f,-0.0110798077053f,0.00646904514538f,-0.00356490738337f,0.00182892417774f,-0.000857917087101f,0.000358490102512f,-0.000127790912235f,3.5780950687e-05f,-6.26940563414e-06f};
                            auto& a=age[size_t(j)].source[i];
                            for(int k=0;k<16;++k){
                                const int delta=2*k+1;
                                const auto& l=age[size_t(j-delta)].source[i];
                                const auto& r=age[size_t(j+delta)].source[i];
                                a.mid+=h[k]*(l.mid+r.mid);a.side+=h[k]*(l.side+r.side);
                            }
                            if(a.audit){
                                const double em=double(a.mid)-a.refMid,es=double(a.side)-a.refSide;
                                d.packetSourceAudit[0]+=em*em+es*es;
                                d.packetSourceAudit[1]+=double(a.refMid)*a.refMid+double(a.refSide)*a.refSide;
                                d.packetSourceAudit[2]=std::max({d.packetSourceAudit[2],std::abs(em),std::abs(es)});
                            }''')
# No unused per-tap reference array in hot age tape. Values needed only
# for exact contribution path.
replace('std::array<float,16> values{},reference{};','std::array<float,16> values{};')
p.write_text(s)
print('Selected faster weighted stereo source sum reconstruction; exact full4x packet retained for independent parity; source audit now isolated weighted mid/side')
