"""Exact raw/legacy table vector route for the pad quick test. CI-only."""
from pathlib import Path

def patch_vector(root):
    h=root/"Source/VectorWarp16.h";s=h.read_text()
    a="void guardedLodTest(const double*,float*) noexcept;"
    b="""// Legacy waveform interpolation: raw bank or original always-bandlimited
// family 37..51, with unchanged non-clean phase warp and bandwidth.
void renderLegacyTable16(double*,const double*,const double*,const float*,const float*,
 double,double,int,float,float,const WarpedFrameRead&,bool,bool,float,float,float&,float&) noexcept;
"""+a
    assert s.count(a)==1;h.write_text(s.replace(a,b))
    p=root/"Source/VectorWarp16.cpp";s=p.read_text()
    def replace(a,b):
        nonlocal s
        assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
    replace("template<int Mode,bool Guarded>","template<int Mode,bool Guarded,bool Legacy=false,bool RawOnly=false,bool AlwaysBlend=false>")
    replace("if(samePriorMode){qa=", "if(!Legacy&&samePriorMode){qa=")
    # Original raw mode2 is the triangle crossfade, not the clean mode2.
    replace("""            qa=_mm256_mul_pd(qa,_mm256_set1_pd(warpScale));qb=_mm256_mul_pd(qb,_mm256_set1_pd(warpScale));
            // The scalar expression""",
    """            if constexpr(Legacy){
                const auto two=_mm256_set1_pd(2.),amt=_mm256_set1_pd(double(amount));
                const auto va=_mm256_sub_pd(_mm256_mul_pd(a,two),one);
                const auto vb=_mm256_sub_pd(_mm256_mul_pd(b,two),one);
                const auto ta=_mm256_sub_pd(one,_mm256_andnot_pd(_mm256_set1_pd(-0.),va));
                const auto tb=_mm256_sub_pd(one,_mm256_andnot_pd(_mm256_set1_pd(-0.),vb));
                a=_mm256_add_pd(a,_mm256_mul_pd(_mm256_sub_pd(ta,a),amt));
                b=_mm256_add_pd(b,_mm256_mul_pd(_mm256_sub_pd(tb,b),amt));
            }else{
            qa=_mm256_mul_pd(qa,_mm256_set1_pd(warpScale));qb=_mm256_mul_pd(qb,_mm256_set1_pd(warpScale));
            // The scalar expression""")
    replace("""_mm256_cmp_pd(b,half,_CMP_LT_OQ));
        }else if constexpr(Mode==3){""",
            """_mm256_cmp_pd(b,half,_CMP_LT_OQ));
            }
        }else if constexpr(Mode==3){""")
    replace("""        }else if constexpr(Mode==3){
            qa=_mm256_mul_pd(qa,_mm256_set1_pd(warpScale));qb=_mm256_mul_pd(qb,_mm256_set1_pd(warpScale));""",
            """        }else if constexpr(Mode==3){
            if constexpr(!Legacy){qa=_mm256_mul_pd(qa,_mm256_set1_pd(warpScale));qb=_mm256_mul_pd(qb,_mm256_set1_pd(warpScale));}""")
    replace("if constexpr(Mode!=0){qa=", "if constexpr(Mode!=0&&!Legacy){qa=")
    replace("""        auto loda=Guarded?guardedLod4(qa):referenceLod4(qa),lodb=Guarded?guardedLod4(qb):referenceLod4(qb);""",
            """        __m256 value;
        if constexpr(RawOnly){
            value=warpTableInterpolation(frame.rawFirst,x,y,frac);
            if(AlwaysBlend||frame.band.frameMix!=0.f){
                const auto other=warpTableInterpolation(frame.rawSecond,x,y,frac);
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }else{
        auto loda=Guarded?guardedLod4(qa):referenceLod4(qa),lodb=Guarded?guardedLod4(qb):referenceLod4(qb);""")
    replace("        auto value=warpTableInterpolation(frame.band.first,lx,ly,frac);","        value=warpTableInterpolation(frame.band.first,lx,ly,frac);")
    replace("""        const auto mid=_mm256_mul_ps(value,_mm256_mul_ps(level8,_mm256_loadu_ps(weights+i)));""",
            """        }
        const auto mid=_mm256_mul_ps(value,_mm256_mul_ps(level8,_mm256_loadu_ps(weights+i)));""")
    a="WARPFN void renderVectorWarp16Guarded("
    assert s.count(a)==1
    # Explicit switch keeps each warp specialization outside the 16-lane loop.
    b="""template<bool RawOnly,bool AlwaysBlend>
WARPI void vectorLegacyDispatch(double* p,const double* ratios,const double* spreads,const float* weights,const float* stereo,
 double rate,double offset,int mode,float amount,float modulator,const WarpedFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
 switch(mode){
 case 0:vectorWarp16<0,false,true,RawOnly,AlwaysBlend>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,false,0,0,frame,level,width,raw,side);break;
 case 1:case 4:vectorWarp16<1,false,true,RawOnly,AlwaysBlend>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,false,0,0,frame,level,width,raw,side);break;
 case 2:vectorWarp16<2,false,true,RawOnly,AlwaysBlend>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,false,0,0,frame,level,width,raw,side);break;
 case 3:vectorWarp16<3,false,true,RawOnly,AlwaysBlend>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,false,0,0,frame,level,width,raw,side);break;
 }
}
WARPFN void renderLegacyTable16(double* p,const double* ratios,const double* spreads,const float* weights,const float* stereo,
 double rate,double offset,int mode,float amount,float modulator,const WarpedFrameRead& frame,bool rawOnly,bool alwaysBlend,
 float level,float width,float& raw,float& side) noexcept {
 if(rawOnly){if(alwaysBlend)vectorLegacyDispatch<true,true>(p,ratios,spreads,weights,stereo,rate,offset,mode,amount,modulator,frame,level,width,raw,side);
 else vectorLegacyDispatch<true,false>(p,ratios,spreads,weights,stereo,rate,offset,mode,amount,modulator,frame,level,width,raw,side);}
 else vectorLegacyDispatch<false,false>(p,ratios,spreads,weights,stereo,rate,offset,mode,amount,modulator,frame,level,width,raw,side);
}
"""+a
    s=s.replace(a,b);p.write_text(s)

def patch_processor(root):
    p=root/"Source/PluginProcessor.cpp";s=p.read_text()
    # Reuse the existing immutable legacy lookup bank, including its original
    # generation and float arithmetic. Do not substitute the normalized
    # builtin frame-zero or clean physical bank for legacy oscillatorSample.
    a="float SpaceInfinityProcessor::oscillatorSample(double phase,int wave){\n    if(wave>=31)return oscillatorFrameSample(phase,wave,0);\n    if(wave<4)return osc(phase,wave);\n    static const auto tables=[]"
    b="namespace {\nconst std::array<std::array<float,512>,26>& legacyBasicTablesForPadProbe(){\n    static const auto tables=[]"
    assert s.count(a)==1;s=s.replace(a,b)
    a="    const auto& table=tables[size_t(juce::jlimit(4,29,wave)-4)];"
    b="""    return tables;
}
}
float SpaceInfinityProcessor::oscillatorSample(double phase,int wave){
    if(wave>=31)return oscillatorFrameSample(phase,wave,0);
    if(wave<4)return osc(phase,wave);
    const auto& table=legacyBasicTablesForPadProbe()[size_t(juce::jlimit(4,29,wave)-4)];"""
    assert s.count(a)==1;s=s.replace(a,b)
    a="                // Same immutable table/mipmap bank and exact existing LOD"
    b="""                // Non-clean factory pads use the original raw harmonic
                // bank or scanned raw frames. 37..51 retain their original
                // increment-dependent bandlimiting, with raw warp geometry.
                if(diagnosticPadTables&&renderOversampling==4&&sharedUnison&&!cleanVco&&count>1&&
                   shape>=4&&shape<=51&&warp>=0&&warp<=4&&
                   (!manualUnison||(wtSpread[oscIndex]==0.f&&(warp==0||warpSpread[oscIndex]==0.f)))&&
                   std::isfinite(rate)&&std::isfinite(scan)&&std::isfinite(amount)&&std::isfinite(modulator)&&canVectorWarp16()){
                    const float position=juce::jlimit(0.f,1.f,scan);
                    infinity::WarpedFrameRead read{};
                    if(shape==30){
                        const auto& table=*renderTable.table;
                        const float pos=position*float(table.count-1);
                        const int a=int(pos),b=std::min(a+1,table.count-1);
                        read.rawFirst=table.frames[size_t(a)].data();read.rawSecond=table.frames[size_t(b)].data();
                        read.band.frameMix=pos-a;
                    }else if(shape<30&&position==0.f){
                        read.rawFirst=read.rawSecond=legacyBasicTablesForPadProbe()[size_t(shape-4)].data();
                    }else if(shape<37){
                        const int family=shape>30?shape-1:shape;
                        const float pos=position*16;
                        const int a=std::min(15,int(pos));
                        read.rawFirst=builtinTableBank().data()+(family*17+a)*512;read.rawSecond=read.rawFirst+512;
                        read.band.frameMix=pos-a;
                    }else{
                        read=infinity::WarpedFrameRead::prepare(builtinMipBank().data(),builtinTableBank().data(),shape-1,position);
                    }
                    infinity::renderLegacyTable16(phaseBank.data(),rates.data(),geometry.spread.data(),
                        geometry.weights.data(),geometry.stereoSpread.data(),rate,detuneOffset,
                        warp,juce::jlimit(0.f,1.f,amount),modulator,read,shape<37,shape==30,stackLevel,width,raw,rawSide);
                    if(diagnosticCountPadTables)++diagnosticPadTableCounts[shape==30?7u:shape<37?6u:8u];
                    rememberWarp();return;
                }
                // Same immutable table/mipmap bank and exact existing LOD"""
    assert s.count(a)==1;s=s.replace(a,b);p.write_text(s)
    p=root/"Source/PluginProcessor.h";s=p.read_text()
    for a,b in (("std::array<uint64_t,6> diagnosticPadTableCounts{};","std::array<uint64_t,9> diagnosticPadTableCounts{};"),("std::array<uint64_t,6> padTableCountsForTesting()","std::array<uint64_t,9> padTableCountsForTesting()")):
        assert s.count(a)==1;s=s.replace(a,b)
    p.write_text(s)
