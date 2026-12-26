#pragma once
#include "CoreReference.h"
#include "CohortSource.h"
namespace packedcore {
template<class T> struct alignas(32) Lanes { T v[8]{}; };
struct alignas(32) Group {
    cohort::Pitch pitch;
    Lanes<float> gain[2],width[2],alpha,fc,res,centre,env,onsetGain;
    Lanes<double> g[2],reciprocal[2],damping[2];
    uint8_t active=0,retire=0,onset=0;
    void set(int lane,const par::Frame::Local& q,int mode){
        const int bit=1<<lane;
        active=uint8_t((active&~bit)|(q.active?bit:0));
        retire=uint8_t((retire&~bit)|(q.retire?bit:0));
        onset=uint8_t((onset&~bit)|(q.onset?bit:0));
        if(!q.active)return;
        pitch.rate[lane]=q.rate;pitch.base[lane]=q.base;
        for(int o=0;o<2;++o){gain[o].v[lane]=q.gain[o];width[o].v[lane]=q.width[o];}
        alpha.v[lane]=q.alpha;fc.v[lane]=q.fc;res.v[lane]=q.res;
        centre.v[lane]=q.centre;env.v[lane]=q.env;onsetGain.v[lane]=q.onset?q.onsetGain:1.f;
        if(mode==4){
            g[0].v[lane]=q.filter.g;reciprocal[0].v[lane]=q.filter.reciprocal;damping[0].v[lane]=q.filter.damping;
            g[1].v[lane]=q.second.g;reciprocal[1].v[lane]=q.second.reciprocal;damping[1].v[lane]=q.second.damping;
        }
    }
    par::Frame::Local at(int lane,int mode)const {
        par::Frame::Local q{};const int bit=1<<lane;
        q.active=active&bit;q.retire=retire&bit;q.onset=onset&bit;
        if(q.active){
            q.rate=pitch.rate[lane];q.base=pitch.base[lane];
            for(int o=0;o<2;++o){q.gain[o]=gain[o].v[lane];q.width[o]=width[o].v[lane];}
            q.alpha=alpha.v[lane];q.fc=fc.v[lane];q.res=res.v[lane];q.centre=centre.v[lane];q.env=env.v[lane];q.onsetGain=onsetGain.v[lane];
            if(mode==4){q.filter.g=g[0].v[lane];q.filter.reciprocal=reciprocal[0].v[lane];q.filter.damping=damping[0].v[lane];q.second.g=g[1].v[lane];q.second.reciprocal=reciprocal[1].v[lane];q.second.damping=damping[1].v[lane];}
        }
        return q;
    }
};
struct alignas(32) Frame {
    float scan=0;
    Group group[3];
    par::Frame::Local at(int j,int mode)const {return group[j/8].at(j&7,mode);}
};
struct Input: par::Input {const Frame* packed=nullptr;};
}
