#include "VariableStage0928.h"
#include "StereoCircuitKernels.h"
#include <random>
#include <iostream>
#include <cstring>
#include <chrono>
#include <iomanip>
int main(){
    using namespace infinity;using namespace variable0928;
    std::mt19937 rng(9281226);std::uniform_real_distribution<float> rnd(-1,1);
    uint64_t checked=0,states=0,errors=0,approxErrors=0;
    long double err=0,power=0;float maxerr=0;
    for(double rate:{176400,192000,384000})for(int pattern=0;pattern<4;++pattern){
        SignatureCoefficients sc;sc.prepare(rate);
        SignatureVoice::Colour pre[3],post[3];
        AnalogueColour colourState[3];
        DriveTape dt;ColourTape ct;SignatureTape st;Scratch scratch;
        float original[512],candidate[512],approx[512];
        uint64_t comps=0,changed=0;long double ep=0,pp=0;float mx=0;
        for(int block=0;block<512;++block){
            // Random short/partial/whole tiles; zero paths, toggles, high input,
            // moving coefficients and different initial history every run.
            int n=1+int(rng()%256);
            std::array<MusicalDrive,256> driveSettings;
            std::array<AnalogueColourSettings,256> colourSettings;
            std::array<float,256> signatureAmount;
            for(int k=0;k<n;++k){
                int age=block*256+k;
                float q=pattern==0?.32f:pattern==1?float(.5+.5*std::sin(age*.00037)):pattern==2?((age%17)==0?0.f:.64f):float(.5+.5*std::sin(age*.17));
                if(pattern>=2&&age%13==0)q=0;
                signatureAmount[k]=q;st.set(k,q);
                driveSettings[k].configure(q*.7f,20);
                dt.set(k,driveSettings[k]);
                colourSettings[k]=AnalogueColourSettings::voltage(q*.7f,q*.2f,q*.45f,q*.3f,rate,1.2f);
                ct.set(k,colourSettings[k],true);
                original[2*k]=candidate[2*k]=approx[2*k]=rnd(rng)*(pattern==3?5.f:.15f);
                original[2*k+1]=candidate[2*k+1]=approx[2*k+1]=rnd(rng)*(pattern==3?5.f:.15f);
            }
            for(int k=0;k<n;++k){
                auto& l=original[2*k];auto& r=original[2*k+1];
                if(signatureAmount[k]>0)pre[0].process(l,r,signatureAmount[k],sc,false);
                l=driveSettings[k].process(l);r=driveSettings[k].process(r);
                auto c=colourPair(colourState[0],colourSettings[k],l,r);l=c[0];r=c[1];
                if(signatureAmount[k]>0)post[0].process(l,r,signatureAmount[k],sc,true);
            }
            for(int mode:{1,2}){
                auto* v=mode==1?candidate:approx;
                signature(v,n,scratch,pre[mode].dc.data(),st,sc,false);
                drive(v,n,dt,mode==2);
                colour(v,n,scratch,colourState[mode],ct,mode==2);
                signature(v,n,scratch,post[mode].dc.data(),st,sc,true);
            }
            for(int k=0;k<2*n;++k){++checked;++comps;
                if(std::memcmp(&original[k],&candidate[k],sizeof(float)))++errors;
                double d=double(approx[k])-original[k];ep+=d*d;pp+=double(original[k])*original[k];mx=std::max(mx,float(std::abs(d)));if(d!=0)++changed;
            }
            const auto same=[&](int i){return pre[0].dc==pre[i].dc&&post[0].dc==post[i].dc&&colourState[0].memory==colourState[i].memory&&colourState[0].input==colourState[i].input&&colourState[0].output==colourState[i].output;};
            ++states;if(!same(1)){++errors;std::cerr<<"state mismatch "<<rate<<' '<<pattern<<' '<<block<<'\n';return 3;}
        }
        std::cout<<rate<<','<<pattern<<','<<comps<<','<<changed<<','<<std::setprecision(10)<<(ep>0?10*std::log10(ep/pp):-999.)<<','<<mx<<'\n';
        err+=ep;power+=pp;maxerr=std::max(maxerr,mx);approxErrors+=changed;
    }
    std::cerr<<"exact checks "<<checked<<" state checks "<<states<<" errors "<<errors<<" approximate differing "<<approxErrors<<" approx dB "<<10*std::log10(err/power)<<" max "<<maxerr<<'\n';
    return errors?2:0;
}
