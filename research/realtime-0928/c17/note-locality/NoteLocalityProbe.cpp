// Diagnostic only: uses unmodified Space Infinity SignatureVoice source.
// Uncoupled note stages, pre-generated source inputs. Single thread.
#include "SignatureVoicing.h"
#include <chrono>
#include <bit>
#include <vector>
#include <algorithm>
#include <iostream>
#include <iomanip>
#include <random>
#include <cstring>
#include <numeric>

struct Input {float a,as,b,bs; double f; float env;};
struct Stereo {float l,r;};
constexpr int samples=1024, maxNotes=24;
struct Case {
    std::array<infinity::SignatureVoice,maxNotes> state{};
    infinity::SignatureCoefficients c;
    std::vector<Input> input=std::vector<Input>(samples*maxNotes);
    std::vector<Stereo> output=std::vector<Stereo>(samples);
    int notes;
    explicit Case(int n, bool drift):notes(n){
        c.prepare(192000);
        for(int v=0;v<notes;++v)for(int s=0;s<samples;++s){
            double f=110.*std::exp2(v/12.);
            if(drift)f*=1.+.00004*std::sin(.002*s+.53*v);
            const auto t=float(s)*float(f/192000);
            const float a=2.f*(t-int(t))-1;
            const float b=std::sin(6.2831853f*t*1.002f+.2f*v);
            input[v*samples+s]={a,.6f*b,.7f*b,.3f*a,f,.8f+.15f*std::sin(.001f*s+.1f*v)};
        }
    }
    Stereo step(int v,int s){
        const auto &i=input[v*samples+s];auto &st=state[v];
        float a=i.a,as=i.as,b=i.b,bs=i.bs;
        st.oscillator(0,a,as,.8f,16,true,c,i.f);
        st.oscillator(1,b,bs,.8f,16,true,c,2.*i.f);
        float mid=a+b,side=as+bs;
        st.preFilter(mid,side,.8f,c);
        st.resonanceBody(mid,side,.8f,1,.2f,3000,c);
        float l=(mid+side)*.14f*i.env,r=(mid-side)*.14f*i.env;
        st.postVca(l,r,.8f,c);
        return {l,r};
    }
    template<int tile> void process(){
        std::fill(output.begin(),output.end(),Stereo{});
        // For every time s, addition happens in the same canonical v order.
        // Tile==1 is sample-major, tile>1 completes one note within the tile.
        for(int s=0;s<samples;s+=tile)
            for(int v=0;v<notes;++v)
                for(int j=s;j<std::min(s+tile,samples);++j){
                    const auto x=step(v,j);output[j].l+=x.l;output[j].r+=x.r;
                }
    }
    void dispatch(int tile){
        switch(tile){case 1:process<1>();break;case 4:process<4>();break;
        case 8:process<8>();break;case 16:process<16>();break;
        case 32:process<32>();break;case 64:process<64>();break;default:std::abort();}
    }
};
bool exact(const Case&a,const Case&b){
    for(int i=0;i<samples;++i)
        if(std::bit_cast<uint32_t>(a.output[i].l)!=std::bit_cast<uint32_t>(b.output[i].l)||
           std::bit_cast<uint32_t>(a.output[i].r)!=std::bit_cast<uint32_t>(b.output[i].r))return false;
    return true;
}
volatile float sink=0;
double trial(Case&c,int tile,int blocks){
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<blocks;++i){c.dispatch(tile);sink=c.output[i%samples].l;}
    return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/blocks;
}
int main(){
    std::cout<<"notes,drift,tile,repetition,baseline_us,candidate_us,gain_pct,exact\n";
    for(int n:{8,16,24})for(bool drift:{false,true})for(int tile:{4,8,16,32,64}){
        Case a(n,drift),b(n,drift);
        bool eq=true;
        for(int k=0;k<7;++k){a.dispatch(1);b.dispatch(tile);eq&=exact(a,b);}
        if(!eq)return 1;
        for(int rep=0;rep<5;++rep){
            double a1=trial(a,1,80),b1=trial(b,tile,80),b2=trial(b,tile,80),a2=trial(a,1,80);
            eq&=exact(a,b);
            std::cout<<n<<','<<drift<<','<<tile<<','<<rep<<','<<(a1+a2)*.5<<','<<(b1+b2)*.5<<','<<100*(1-(b1+b2)/(a1+a2))<<','<<eq<<'\n';
            if(!eq)return 2;
        }
        std::cout.flush();
    }
}
