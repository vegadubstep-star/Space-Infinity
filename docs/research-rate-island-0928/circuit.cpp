#include "AnalogueCircuit.h"
#include <cmath>
#include <cstddef>
extern "C" void circuit(const float* in,const float* cut,const float* res,const float* env,float* out,size_t n,double rate,int mode,float drive){
    PreparedAnalogueSvf q,q2;
    AnalogueLadder ladder[2];
    AcidResonantFilter acid[2];
    double state[2][2]{},cascade[2][2]{};
    constexpr double pi=3.14159265358979323846;
    for(size_t i=0;i<n;i++){
        const double g=std::tan(pi*std::clamp(double(cut[i]),20.,.45*rate)/rate);
        const auto r=res[i];
        if(mode==1||mode==4){q.prepare(g,1.4142f-r*1.34f);if(mode==4)q2.prepare(g,1.4142f);}
        const auto* lc=mode==5?&ladder[0].prepare(g/(1+g),r,drive,.25f):nullptr;
        const auto* ac=mode==6?&acid[0].prepare(g,r,drive):nullptr;
        for(size_t ch=0;ch<2;ch++){
            float y=0;
            const auto x=in[2*i+ch];
            if(mode==1||mode==4){y=q.process(x,state[ch])[0];if(mode==4)y=q2.process(y,cascade[ch])[0];}
            else if(mode==5)y=ladder[ch].processPrepared(x,*lc);
            else if(mode==6)y=acid[ch].processPrepared(x,*ac);
            out[2*i+ch]=y*env[i];
        }
    }
}
// Research matched-pole, finite-numerator time-varying direct form I.
// Coefficients externally prepared. 9 input taps, 2 output histories.
extern "C" void matched(const float* in,const double* coeff,float* out,size_t n){
    double history[2][9]{}, y1[2]{},y2[2]{};
    for(size_t i=0;i<n;i++){
        const double* c=coeff+i*11;
        for(size_t j=0;j<2;j++){
            for(int k=8;k>0;k--)history[j][k]=history[j][k-1];
            history[j][0]=in[2*i+j];
            double y=0;
            for(int k=0;k<9;k++)y+=c[k]*history[j][k];
            y-=c[9]*y1[j]+c[10]*y2[j];
            y2[j]=y1[j];y1[j]=y;
            out[2*i+j]=float(y);
        }
    }
}
