#include "SharedSpectrum.inc"
void analyse(){analyseBuffer(m,k==6&&analyser.getSelectedId()==1?0:2,bank);}
// Complex sum of the same residual bands used by Engine::multi at current gain.
double multiResponse(double f,double sr){
 using Z=std::complex<double>;
 auto response=[&](Co c){Z z(0,std::tan(pi*f/sr)/c.g);return (c.l+c.m*z+c.h*z*z)/(1.+c.k*z+z*z);};
 double cuts[]={v[2],v[3],v[4]};std::sort(cuts,cuts+3);
 bool solo=false;for(int j=0;j<6;j++)solo|=v[19+12*j]>.5;
 auto gain=[&](int j){int n=14+12*j;return v[n+6]?0.:v[n]+m.meter[j].load();};
 Z left=1,sum=0;
 for(int j=1;j<=4;j++){
 Z band=left;if(j<4){Z lp=response(co(3,cuts[j-1],0,.70710678,sr));band*=v[11]?lp*lp:lp;}
 left-=band;if(!solo||v[19+12*j])sum+=band*db(gain(j));
 }
 for(int j:{0,5}){int n=14+12*j;
 if(!solo)sum*=response(co(0,v[n+9],gain(j),v[n+10],sr));
 else if(v[n+5])sum+=response(co(5,v[n+9],0,v[n+10],sr))*db(gain(j));}
 return std::abs(sum)*db(v[10]);
}
