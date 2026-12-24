#include "NativeEdgeQuality.h"
#include <cstdio>
int main(){const auto& t=infinity::nativeedge::table(true);for(int i=0;i<=t.points;++i)std::printf("%.10g\n",t.data()[i]);}
