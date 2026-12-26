#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/GinActualCohort0928.h"
#include "PriorBank.h"
#include <bit>
#include <iostream>
#include <memory>
#include <chrono>
#include <iomanip>
#include <random>
#include <cstring>
using namespace infinity::gin0928;
int main(){
  math::TanhTable mathTable;
  double maxSin=0.,maxExp=0.,maxTanh=0.;
  for(int i=0;i<=2000000;++i){
      const double x=-15.+30.*i/2000000.;
      const float y=float(-8.1+16.2*i/2000000.);
      const float z=float(-5.+10.*i/2000000.);
      maxSin=std::max(maxSin,std::abs(std::sin(x)-math::sine(x)));
      maxExp=std::max(maxExp,std::abs(double(math::exp2(y))/std::exp2(y)-1.));
      maxTanh=std::max(maxTanh,std::abs(double(mathTable.read(z))-std::tanh(z)));
  }
  assert(maxSin<1e-11&&maxExp<2e-7&&maxTanh<2e-7);
  for(int i=0;i<250000;++i){
      float x[8],y[8];
      for(int j=0;j<8;++j)x[j]=float(-12.+24.*(8*i+j)/2000000.);
      boundedTanhEight(mathTable,x,y);
      for(int j=0;j<8;++j)assert(std::bit_cast<uint32_t>(y[j])==std::bit_cast<uint32_t>(mathTable.read(x[j])));
  }
  std::cout<<"2M exact bounded scalar/vector tanh including actual libm fallback\n";

  std::cout<<std::setprecision(12)<<"actual scalar bounded math 2000001 each: sin absolute "<<maxSin<<" exp2 relative "<<maxExp<<" tanh absolute "<<maxTanh<<"\n";
  uint64_t ages=0,positive=0,rejected=0;double peak=0,relNum=0,relDen=0;
  std::mt19937 generator(1279608);auto random=[&](){return double(generator())/4294967296.;};
  for(int host:{44100,48000,96000}){
    auto bank=std::make_unique<Bank>(host*4.);
    {
      auto old=std::make_unique<infinity::gin0928_previous::Bank>(host*4.);
      for(int w=0;w<2;++w)for(int b=0;b<bands;++b)
        assert(std::memcmp(bank->tables[w][b].data(),old->tables[w][b].data(),sizeof(Table))==0);
      for(int b=0;b<bands;++b)
        assert(std::memcmp(bank->tables[2][b].data(),bank->tables[2][0].data(),sizeof(Table))==0);
    }
    for(int count=1;count<=8;++count)for(int kind=0;kind<4;++kind){
      double phases[5][8][8];int hints[5][8]{};TilePhase exactTile,boundedTile;
      for(int i=0;i<8;++i)for(int t=0;t<8;++t)phases[0][i][t]=phases[1][i][t]=phases[2][i][t]=phases[3][i][t]=phases[4][i][t]=random();
      for(int n=0;n<6000;++n){
        auto geometry=Geometry::make(count,float(1.2+1.15*std::sin(n*.001653)),1.f);
        CohortLane x[8]{},y[8]{},xx[8]{},yy[8]{};
        for(int j=0;j<8;++j){
          auto& k=x[j].in; k.count=count;k.shape=(j+kind)%shapes;k.width=float(.5+.5*std::sin(n*.005+j*.89));
          k.gain=float(.5+.3*std::sin(n*.0003+j*.7));
          k.localSpread=.03*std::sin(n*.032+j*.5);
          k.baseRate=.01*(1+.5*std::sin(n*.008+j*.4))*std::exp2(j*.31);
          if(kind==1)k.baseRate*=.04;
          if(kind==2)k.baseRate*=8;
          if(kind==3&&n%3==0)k.baseRate*=-1;
          if(kind==3&&n%3==1)k.baseRate*=100;
          x[j].phase=phases[1][j];x[j].hint=&hints[1][j];
          y[j]=x[j];y[j].phase=phases[2][j];y[j].hint=&hints[2][j];
          xx[j]=x[j];xx[j].phase=phases[3][j];xx[j].hint=&hints[3][j];
          yy[j]=x[j];yy[j].phase=phases[4][j];yy[j].hint=&hints[4][j];
        }
        double before[8][8];int beforeHint[8];std::memcpy(before,phases[1],sizeof(before));std::memcpy(beforeHint,hints[1],sizeof(beforeHint));
        if(n==0&&count<8){
          auto invalid=x[7];x[7].in.count=count+1;
          assert(!eightNotes(*bank,geometry.ratio.data(),x,false));
          assert(std::memcmp(before,phases[1],sizeof(before))==0);
          assert(std::memcmp(beforeHint,hints[1],sizeof(beforeHint))==0);
          x[7]=invalid;
        }
        const bool p=eightNotes(*bank,geometry.ratio.data(),x,false),q=eightNotes(*bank,geometry.ratio.data(),y,true);
        assert(p==q);
        assert(eightNotesTile(*bank,geometry.ratio.data(),xx,false,exactTile)==p);
        assert(eightNotesTile(*bank,geometry.ratio.data(),yy,true,boundedTile)==q);
        if(!p){flushTilePhase(exactTile,xx);flushTilePhase(boundedTile,yy);}
        if(n%32==31||n==5999){flushTilePhase(exactTile,xx);flushTilePhase(boundedTile,yy);}
        for(int j=0;j<8;++j){
          if(p){
            assert(xx[j].mid==x[j].mid&&xx[j].side==x[j].side);
            assert(yy[j].mid==y[j].mid&&yy[j].side==y[j].side);
          }else{
            const auto a=prepare(*bank,geometry.ratio.data(),xx[j].in,hints[3][j]);
            const auto b=prepare(*bank,geometry.ratio.data(),yy[j].in,hints[4][j]);
            float m=0,s=0;
            scalar(a,xx[j].phase,count,m,s);scalar(b,yy[j].phase,count,m,s);
          }
        }
        if(!p){
          ++rejected;assert(std::memcmp(before,phases[1],sizeof(before))==0);
          assert(std::memcmp(beforeHint,hints[1],sizeof(beforeHint))==0);
        }else ++positive;
        for(int j=0;j<8;++j){
          const auto ref=prepare(*bank,geometry.ratio.data(),x[j].in,hints[0][j]);
          float m=.173f,s=-.217f;float mm=m,ss=s,mb=m,sb=s;
          scalar(ref,phases[0][j],count,m,s);
          if(p){mm+=x[j].mid;ss+=x[j].side;mb+=y[j].mid;sb+=y[j].side;}
          else{
            const auto a=prepare(*bank,geometry.ratio.data(),x[j].in,hints[1][j]);
            if(count==8)eight(a,x[j].phase,mm,ss);else scalar(a,x[j].phase,count,mm,ss);
            const auto b=prepare(*bank,geometry.ratio.data(),y[j].in,hints[2][j]);
            if(count==8)eight(b,y[j].phase,mb,sb);else scalar(b,y[j].phase,count,mb,sb);
          }
          assert(std::bit_cast<uint32_t>(m)==std::bit_cast<uint32_t>(mm));
          assert(std::bit_cast<uint32_t>(s)==std::bit_cast<uint32_t>(ss));
          for(int t=0;t<8;++t){assert(std::bit_cast<uint64_t>(phases[0][j][t])==std::bit_cast<uint64_t>(phases[1][j][t]));assert(phases[0][j][t]==phases[2][j][t]);}
          assert(hints[0][j]==hints[1][j]&&hints[0][j]==hints[2][j]);
          assert(hints[3][j]==hints[1][j]&&hints[4][j]==hints[2][j]);
          for(int t=0;t<8;++t){
            const double ea=exactTile.count&&t<count?exactTile.phase[t][j]:phases[3][j][t];
            const double eb=boundedTile.count&&t<count?boundedTile.phase[t][j]:phases[4][j][t];
            assert(ea==phases[1][j][t]&&eb==phases[2][j][t]);
          }
          const double em=double(m)-mb,es=double(s)-sb;
          peak=std::max({peak,std::abs(em),std::abs(es)});relNum+=em*em+es*es;relDen+=double(m)*m+double(s)*s;
          ages+=count;
          for(int t=count;t<8;++t)assert(phases[1][j][t]==before[j][t]);
        }
      }
    }
  }
  std::cout<<std::setprecision(12)<<"tap ages "<<ages<<" positive groups "<<positive<<" exact rejected groups "<<rejected<<" same ages exact resident phase/hints/mix and bounded resident mix; peak bounded "<<peak<<" relative dB "<<10*std::log10(relNum/relDen)<<"\n";
  assert(peak<=1.e-6 && 10*std::log10(relNum/relDen)<=-110. && positive>0&&rejected>0);
  // Whole source-stage benchmark with held preread note inputs and actual
  // per-age table selection, phase advance, continuous blend and weights;
  // no claim of processor/host timing.
  auto bank=std::make_unique<Bank>(192000.);
  volatile float sink=0;
  for(int count=1;count<=8;++count){
  const auto g=Geometry::make(count,1.2f,1.f);
  for(int pass=0;pass<6;++pass){
    const int mode=pass<3?pass:5-pass;
    double p[8][8]{};int h[8]{};CohortLane lane[8]{};
    for(int j=0;j<8;++j){lane[j].in={.0012*std::exp2(j*.27),.005,.9f,.35f,count,j%4};lane[j].phase=p[j];lane[j].hint=h+j;}
    const auto start=std::chrono::steady_clock::now();float sum=0;
    for(int n=0;n<40000;++n){
      if(mode==0){for(int j=0;j<8;++j){auto r=prepare(*bank,g.ratio.data(),lane[j].in,h[j]);lane[j].mid=lane[j].side=0;if(count==8)eight(r,p[j],lane[j].mid,lane[j].side);else scalar(r,p[j],count,lane[j].mid,lane[j].side);}}
      else {const bool ok=eightNotes(*bank,g.ratio.data(),lane,mode==2);assert(ok);}
      for(int j=0;j<8;++j)sum+=lane[j].mid;
    }
    sink=sum;
    std::cout<<"bench "<<count<<" "<<mode<<" "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" ms "<<sum<<"\n";
  }
  }
}
