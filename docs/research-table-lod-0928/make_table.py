from pathlib import Path
import math, decimal
decimal.getcontext().prec=70
D=decimal.Decimal
p=Path(__file__).parent/'Source/VectorWarp16.cpp'
s=p.read_text()
a=s.index('WARPI __m128 guardedLod4(');b=s.index('WARPFN void guardedLodTest',a)
old=s[a:b];new=old.replace('guardedLod4','tableGuardedLod4')
start=new.index('    auto upper=');end=new.index('    auto f=_mm256_cvtpd_ps(v);')
table=[D(1)+(D(i)+D('.5'))/16 for i in range(16)]
inv=','.join(format(float(1/i),'.17g') for i in table)
logs=','.join(format(float(i.ln()/D(2).ln()),'.17g') for i in table)
new=new[:start]+f'''    // Local alternative: 16 exact binary centre points in [1,2).
    // |t|<=1/33; degree eight log1p has analytic tail below 4e-15.
    // Same guarded scalar fallback near each float rounding midpoint.
    alignas(32) static constexpr double inverses[16]={{{inv}}};
    alignas(32) static constexpr double logarithms[16]={{{logs}}};
    auto idx64=_mm256_and_si256(_mm256_srli_epi64(bits,48),_mm256_set1_epi64x(15));
    auto idx=_mm256_castsi256_si128(_mm256_permutevar8x32_epi32(idx64,_mm256_setr_epi32(0,2,4,6,0,2,4,6)));
    auto centre=_mm256_add_pd(_mm256_set1_pd(1.03125),_mm256_mul_pd(_mm256_cvtepi32_pd(idx),_mm256_set1_pd(.0625)));
    auto t=_mm256_mul_pd(_mm256_sub_pd(mantissa,centre),_mm256_i32gather_pd(inverses,idx,8));
    auto poly=_mm256_set1_pd(-1./8.);
    for(int k=7;k>=2;--k)poly=_mm256_add_pd(_mm256_set1_pd((k&1?1.:-1.)/k),_mm256_mul_pd(t,poly));
    auto log1p=_mm256_mul_pd(t,_mm256_add_pd(one,_mm256_mul_pd(t,poly)));
    auto v=_mm256_add_pd(exponent,_mm256_add_pd(_mm256_i32gather_pd(logarithms,idx,8),_mm256_mul_pd(_mm256_set1_pd(1.4426950408889634),log1p)));
'''+new[end:]
s=s[:b]+new+s[b:]
s=s.replace('template<int Mode,bool Guarded>','template<int Mode,int Guarded>')
s=s.replace('auto loda=Guarded?guardedLod4(qa):referenceLod4(qa),lodb=Guarded?guardedLod4(qb):referenceLod4(qb);','auto loda=Guarded==2?tableGuardedLod4(qa):Guarded==1?guardedLod4(qa):referenceLod4(qa),lodb=Guarded==2?tableGuardedLod4(qb):Guarded==1?guardedLod4(qb):referenceLod4(qb);')
a=s.index('WARPFN void renderVectorWarp16Guarded(');b=s.index('#undef WARPFN',a)
new=s[a:b].replace('renderVectorWarp16Guarded','renderVectorWarp16Table').replace(',true>',',2>')
s=s[:b]+new+'WARPFN void tableGuardedLodTest(const double* q,float* out) noexcept{_mm_storeu_ps(out,tableGuardedLod4(_mm256_loadu_pd(q)));}\n'+s[b:]
p.write_text(s)
