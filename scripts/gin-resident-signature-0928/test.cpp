#include "SignatureResident8.h"
#include "ManualUnison.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>
using namespace infinity;
using namespace infinity::resident_signature;
struct In {float a[8],as[8],b[8],bs[8],m[8],s[8],bp[8],bps[8],amount[8],gA[8],gB[8],wA[8],wB[8],fA[8],fB[8]; int tapsA,tapsB,topA,topB;float pA,pB,pAL,pAR,pBL,pBR,probeA,probeB,midA,midB,sendA,sendB;};
struct Out {float m[8],s[8],bp[8],bps[8];};
struct Pan {float l,r;bool active; void apply(float& m,float& s) const {if(!active)return;float a=(m+s)*l,b=(m-s)*r;m=(a+b)*.5f;s=(a-b)*.5f;} void apply(V& m,V& s)const{if(!active)return;V a=M(A(m,s),S(l)),b=M(D(m,s),S(r));m=M(A(a,b),S(.5f));s=M(D(a,b),S(.5f));}};
Pan pan(float p){float a=(p+1)*3.14159265358979323846f*.25f;return {p>=1?0:std::cos(a)*1.41421356237f,p<=-1?0:std::sin(a)*1.41421356237f,p!=0};}
struct Canon {SignatureVoice sig[8];UnisonTopologyFade fade[2][8];};
void prepPan(In& q){auto a=pan(q.pA),b=pan(q.pB);q.pAL=a.l;q.pAR=a.r;q.pBL=b.l;q.pBR=b.r;}
void initialize(Canon& c){
    for(int n=0;n<8;++n){for(int k=0;k<2;++k)for(int j=0;j<4;++j){
        c.sig[n].tone[k].low[j]=.005f*(1+n-j+k);
        c.sig[n].tone[k].body[j]=.004f*(2+n+j-k);
        c.sig[n].tone[k].air[j]=.003f*(3-n+j+k);
    }for(int j=0;j<4;++j)c.sig[n].pre.dc[j]=.001f*(n-j+2);}
}
void original(Canon& v,const In& q,const SignatureCoefficients& c,Out& o,bool includePre=true){
    Pan pA{q.pAL,q.pAR,q.pA!=0},pB{q.pBL,q.pBR,q.pB!=0};
    for(int n=0;n<8;++n){
        float raw=q.m[n],side=q.s[n],bp=q.bp[n],bps=q.bps[n];
        float beforeA=raw,beforeSideA=side;raw+=q.a[n];side+=q.as[n];
        auto probe=[&](int osc,float& m,float& s,int taps,float width,float bodyProbe,float midProbe){
            const auto& t=v.sig[n].tone[osc];const float h=1-.06f*q.amount[n]*std::clamp((taps-1)*(1.f/15),0.f,1.f);
            if(bodyProbe>0){if(width>0)s+=h*q.amount[n]*bodyProbe*(t.body[1]-t.low[1]);if(midProbe>0)m+=h*q.amount[n]*midProbe*(t.body[0]-t.low[0]);}
        };
        if(q.amount[n]>0&&q.gA[n]>1.e-8f){float m=raw-beforeA,s=side-beforeSideA;v.sig[n].oscillator(0,m,s,q.amount[n],q.tapsA,q.wA[n]>0,c,q.fA[n]);probe(0,m,s,q.tapsA,q.wA[n],q.probeA,q.midA);raw=beforeA+m;side=beforeSideA+s;}
        v.fade[0][n].apply(q.topA,beforeA,beforeSideA,raw,side,32,1.f/32);pA.apply(raw,side);
        bp+=raw*(1-q.sendA);bps+=side*(1-q.sendA);raw*=q.sendA;side*=q.sendA;
        float beforeB=raw,beforeSideB=side;raw+=q.b[n];side+=q.bs[n];
        {float m=raw-beforeB,s=side-beforeSideB;if(q.amount[n]>0&&q.gB[n]>1.e-8f){v.sig[n].oscillator(1,m,s,q.amount[n],q.tapsB,q.wB[n]>0,c,q.fB[n]);probe(1,m,s,q.tapsB,q.wB[n],q.probeB,q.midB);}pB.apply(m,s);raw=beforeB+m;side=beforeSideB+s;}
        v.fade[1][n].apply(q.topB,beforeB,beforeSideB,raw,side,32,1.f/32);
        bp+=(raw-beforeB)*(1-q.sendB);bps+=(side-beforeSideB)*(1-q.sendB);
        raw=beforeB+(raw-beforeB)*q.sendB;side=beforeSideB+(side-beforeSideB)*q.sendB;
        if(includePre&&q.amount[n]>0)v.sig[n].preFilter(raw,side,q.amount[n],c);
        o.m[n]=raw;o.s[n]=side;o.bp[n]=bp;o.bps[n]=bps;
    }
}
void resident(Bank8& v,UnisonTopologyFade (&fade)[2][8],const In& q,const SignatureCoefficients& c,Out& o,bool includePre=true){
    Pan pA{q.pAL,q.pAR,q.pA!=0},pB{q.pBL,q.pBR,q.pB!=0};
    auto load=[](const float* p){return _mm256_loadu_ps(p);};
    V raw=load(q.m),side=load(q.s),bp=load(q.bp),bps=load(q.bps),amount=load(q.amount);
    auto topology=[&](int osc,int top,V old,V olds,V& m,V& s){
        alignas(32) float a[8],b[8],x[8],y[8];_mm256_store_ps(a,old);_mm256_store_ps(b,olds);_mm256_store_ps(x,m);_mm256_store_ps(y,s);
        for(int n=0;n<8;++n)fade[osc][n].apply(top,a[n],b[n],x[n],y[n],32,1.f/32);
        m=_mm256_load_ps(x);s=_mm256_load_ps(y);
    };
    V beforeA=raw,beforeSideA=side,activeA=GT(load(q.gA),S(1.e-8f));
    raw=A(raw,load(q.a));side=A(side,load(q.as));
    V a=D(raw,beforeA),as=D(side,beforeSideA);
    v.tone[0].process(a,as,amount,activeA,load(q.wA),q.tapsA,c,load(q.fA));
    v.tone[0].probe(a,as,amount,activeA,load(q.wA),q.tapsA,q.probeA,q.midA);
    V maskA=AND(activeA,GT(amount,Z()));raw=B(raw,A(beforeA,a),maskA);side=B(side,A(beforeSideA,as),maskA);
    topology(0,q.topA,beforeA,beforeSideA,raw,side);pA.apply(raw,side);
    bp=A(bp,M(raw,S(1-q.sendA)));bps=A(bps,M(side,S(1-q.sendA)));raw=M(raw,S(q.sendA));side=M(side,S(q.sendA));
    V beforeB=raw,beforeSideB=side,activeB=GT(load(q.gB),S(1.e-8f));
    raw=A(raw,load(q.b));side=A(side,load(q.bs));
    V b=D(raw,beforeB),bs=D(side,beforeSideB);
    v.tone[1].process(b,bs,amount,activeB,load(q.wB),q.tapsB,c,load(q.fB));
    v.tone[1].probe(b,bs,amount,activeB,load(q.wB),q.tapsB,q.probeB,q.midB);
    pB.apply(b,bs);raw=A(beforeB,b);side=A(beforeSideB,bs);
    topology(1,q.topB,beforeB,beforeSideB,raw,side);
    bp=A(bp,M(D(raw,beforeB),S(1-q.sendB)));bps=A(bps,M(D(side,beforeSideB),S(1-q.sendB)));
    raw=A(beforeB,M(D(raw,beforeB),S(q.sendB)));side=A(beforeSideB,M(D(side,beforeSideB),S(q.sendB)));
    if(includePre)v.pre.process(raw,side,amount,c);
    _mm256_storeu_ps(o.m,raw);_mm256_storeu_ps(o.s,side);_mm256_storeu_ps(o.bp,bp);_mm256_storeu_ps(o.bps,bps);
}
void eq(const float& a,const float& b){if(std::memcmp(&a,&b,4)){std::fprintf(stderr,"mismatch %.9g %.9g\n",a,b);std::abort();}}
void compare(const SignatureVoice& a,const SignatureVoice& b){
    for(int k=0;k<2;++k){auto& x=a.tone[k];auto& y=b.tone[k];
        for(int j=0;j<4;++j){eq(x.low[j],y.low[j]);eq(x.body[j],y.body[j]);eq(x.air[j],y.air[j]);}
        eq(x.profile.lower,y.profile.lower);eq(x.profile.upper,y.profile.upper);eq(x.profile.air,y.profile.air);eq(x.profile.bodyGain,y.profile.bodyGain);eq(x.profile.bassGain,y.profile.bassGain);eq(x.profile.airLoss,y.profile.airLoss);eq(x.profile.previousFrequency,y.profile.previousFrequency);eq(x.profile.previousPole,y.profile.previousPole);
    }for(int k=0;k<4;++k)eq(a.pre.dc[k],b.pre.dc[k]);
}
int main(){
    std::mt19937 rng(481516);std::uniform_real_distribution<float> u(0,1);
    auto rand=[&]{return u(rng);};constexpr int N=16384;
    std::vector<In> data(N);for(int i=0;i<N;++i){auto&q=data[i];q.tapsA=1+(i/101)%8;q.tapsB=1+(i/103)%8;q.topA=q.tapsA;q.topB=q.tapsB;q.pA=i%3?0:rand()*2-1;q.pB=i%5?0:rand()*2-1;q.probeA=i%3?.2f:0;q.probeB=i%7?.3f:0;q.midA=.11f;q.midB=.24f;q.sendA=rand();q.sendB=rand();
        for(int n=0;n<8;++n){q.a[n]=rand()*2-1;q.as[n]=rand()-.5f;q.b[n]=rand()*2-1;q.bs[n]=rand()-.5f;q.m[n]=rand()*.1f;q.s[n]=rand()*.1f;q.bp[n]=rand()*.1f;q.bps[n]=rand()*.1f;q.amount[n]=i%17==0?0:rand();q.gA[n]=(i+n)%19?rand():0;q.gB[n]=(i+n)%23?rand():0;q.wA[n]=(i+n)%29?rand():0;q.wB[n]=(i+n)%31?rand():0;q.fA[n]=i%3==0?110.f+10.f*n:55.f+rand()*3000.f;q.fB[n]=i%5==0?220.f+20.f*n:55.f+rand()*3000.f;}prepPan(q);
    }
    uint64_t ages=0,flush=0;for(double sr:{176400.,192000.,384000.}){
        SignatureCoefficients c;c.prepare(sr);Canon a{},b{};initialize(a);initialize(b);Bank8 w;w.load(b.sig);Out x{},y{};
        for(int i=0;i<N;++i){
            original(a,data[i],c,x);resident(w,b.fade,data[i],c,y);for(int n=0;n<8;++n){eq(x.m[n],y.m[n]);eq(x.s[n],y.s[n]);eq(x.bp[n],y.bp[n]);eq(x.bps[n],y.bps[n]);++ages;}
            if(i%32==31){w.save(b.sig);for(int n=0;n<8;++n){compare(a.sig[n],b.sig[n]);++flush;}w.load(b.sig);}
        }
    }
    std::printf("AB + pre-signature exact chronological lane ages %llu, 32-age canonical flush state comparisons %llu\n",(unsigned long long)ages,(unsigned long long)flush);
    SignatureCoefficients c;c.prepare(192000);
    for(int scenario:{0,1,2}){
        // Scenario 0: held chord controls. 1: slow motion including pitch
        // glide, infrequent topology changes. 2: adversarial moving controls
        // above. Benchmark AB only; actual pre-signature already lives
        // in the existing PadFrameBank and must not be counted twice.
        for(int i=0;i<N;++i)if(scenario<2){
            auto&q=data[i]; float t=std::sin(float(i)*.0004f);
            q.tapsA=scenario==0?8:1+(i/4096)%8; q.tapsB=scenario==0?8:1+(i/2048)%8;q.topA=q.tapsA;q.topB=q.tapsB;
            q.pA=.23f;q.pB=-.14f;q.probeA=.19f;q.probeB=.27f;q.midA=.11f;q.midB=.24f;q.sendA=.91f;q.sendB=.82f;
            for(int n=0;n<8;++n){q.amount[n]=.66f;q.gA[n]=.2f;q.gB[n]=.24f;q.wA[n]=.72f+(scenario==1?.1f*t:0);q.wB[n]=.84f+(scenario==1?.07f*t:0);
                q.fA[n]=110.f+10.f*n+(scenario==1?23.f*t:0);q.fB[n]=220.f+20.f*n+(scenario==1?46.f*t:0);}prepPan(q);
        }
        Canon a{},b{};initialize(a);initialize(b);Bank8 w;w.load(b.sig);Out x{},y{};
        for(int i=0;i<N;++i){original(a,data[i],c,x,false);resident(w,b.fade,data[i],c,y,false);for(int n=0;n<8;++n){eq(x.m[n],y.m[n]);eq(x.s[n],y.s[n]);eq(x.bp[n],y.bp[n]);eq(x.bps[n],y.bps[n]);}
            if(i%32==31){w.save(b.sig);for(int n=0;n<8;++n)compare(a.sig[n],b.sig[n]);w.load(b.sig);}}
        std::printf("AB-only scenario %d exact %d lanes, canonical flush lane checks %d\n",scenario,N*8,N*8/32);
        double checksum=0;
        for(int arm:{0,1,1,0,0,1,1,0}){
            Canon v{};initialize(v);Bank8 w;w.load(v.sig);Out z{};auto begin=std::chrono::steady_clock::now();
            for(int repeat=0;repeat<16;++repeat)for(int i=0;i<N;++i){if(arm){resident(w,v.fade,data[i],c,z,false);if(i%32==31){w.save(v.sig);w.load(v.sig);}}else original(v,data[i],c,z,false);checksum+=z.m[i%8];}
            auto end=std::chrono::steady_clock::now();std::printf("AB-only scenario %d arm %d %.3f ms checksum %.12g\n",scenario,arm,std::chrono::duration<double,std::milli>(end-begin).count(),checksum);
        }
        if(scenario==1)break; // adversarial scenario was tested above
    }
}
