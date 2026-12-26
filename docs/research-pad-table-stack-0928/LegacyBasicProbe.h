#pragma once
#include <array>
#include <algorithm>
#include <cmath>
inline const std::array<std::array<float,512>,26>& legacyBasicTablesForPadProbe(){
    static const auto tables=[]{
        std::array<std::array<float,512>,26> result{};
        constexpr float harmonics[][5]={
            {1,.52f,.11f,-.22f,-.25f},{1,-.52f,.11f,.22f,-.25f},{1,.32f,.12f,.04f,0},
            {1,0,-.62f,0,.2f},{.25f,1,.1f,.22f,0},{.1f,1,0,-.2f,.07f},
            {1,.18f,.74f,.55f,.17f},{1,.8f,.25f,.1f,.05f},{.45f,.2f,.23f,.7f,1},
            {1,0,.65f,0,.44f},{1,0,.24f,0,-.32f},{1,.64f,.48f,.32f,.22f},
            {1,.35f,.18f,.1f,.04f},{1,.5f,0,.22f,0},{1,.8f,.5f,.2f,0},
            {1,.05f,.4f,0,.45f},{1,.08f,-.35f,.08f,.65f},{.4f,.65f,-.6f,.4f,.56f},
            {1,-.7f,.45f,-.33f,.27f},{1,.72f,-.5f,.33f,-.25f},{1,-.35f,.14f,.14f,-.08f},
            {1,.3f,.16f,-.13f,-.22f},{1,.78f,.6f,.48f,.38f},{1,1,.33f,.5f,.2f},
            {1,.14f,.8f,.1f,.18f},{1,.24f,.08f,0,0}};
        for(size_t shape=0;shape<result.size();++shape){
            float peak=0.0f;
            for(size_t i=0;i<result[shape].size();++i){
                const double angle=(2*3.14159265358979323846264338327950288)*double(i)/512.0;
                for(size_t h=0;h<5;++h)
                    result[shape][i]+=harmonics[shape][h]*float(std::sin(angle*double(h+1)));
                peak=std::max(peak,std::abs(result[shape][i]));
            }
            for(auto& sample:result[shape])sample/=peak;
        }
        return result;
    }();
    return tables;
}
