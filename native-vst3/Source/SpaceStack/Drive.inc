// Drive is a morph for the editable curves and rate reduction for sample hold.
inline double driveScale(int m,double d){
 switch(m){
 case 0:return 1+5*d+10*d*d;
 case 1:return 1+1.4*d+5*d*d;
 case 2:return 1+11*d+20*d*d;
 case 3:return 1+7*d+13*d*d;
 case 4:return 1+10*d+12*d*d;
 case 5:return 1+12*d+6*d*d;
 case 6:return 1+4*d+10*d*d;
 case 7:return 1+5*d;
 case 9:return 1+5*d+7*d*d;
 case 10:return 1+4*d;
 default:return 1;
 }
}
inline double drivenShape(const V& p,double x,double drive){
 int m=int(p[2]);double d=p[7]*.01,t=x*drive;
 switch(m){
 case 0:{ // Biased soft knee with a longer negative half cycle.
  double z=t+.62;return z/std::sqrt(1+z*z)-.62/std::sqrt(1+.62*.62);}
 case 1:return t/std::sqrt(1+t*t);
 case 2:return clip(t,-1,1);
 case 3:{ // Single diode. Smooth forward conduction, small reverse leakage.
  double bias=.16+.18*d,z=t-bias,w=.09;
  double forward=.5*(z+std::sqrt(z*z+w*w)+bias-std::sqrt(bias*bias+w*w));
  double u=(1-.92*d)*t+1.35*d*forward;
  return u/std::sqrt(1+.48*u*u);}
 case 4:{ // Opposed diodes with a narrow crossover and a hard outer knee.
  double gap=.035+.32*d,u=std::abs(t),v=std::max(0.,u-gap);
  double conducting=v*v/(v+.045);
  return std::copysign(clip(.13*u+1.65*conducting,0,1),t);}
 case 5:{ // Round only the fold corners, leaving the straight ramps intact.
  double v=t+1,r=1-std::abs(v-4*std::floor(v*.25)-2);
  double width=.06+.30*d,edge=std::max(0.,std::abs(r)-1+width);
  return r-std::copysign(edge*edge/(4*width),r);}
 case 6:return std::sin(t);
 case 7:{double a=std::max(0.,std::abs(t)-(.025+.23*d));
  double square=std::copysign(clip(a*a*(2+22*d),0,1),t);
  double amount=clip(3.2*d);return (1-amount)*x+amount*square;}
 case 8:return x;
 case 9:{ // Positive lobe turns back through zero. Negative lobe saturates.
  if(t<0)return t/std::sqrt(1+3*t*t);
  double u=t*(1+2*d);
  return (u/(1+u*u))*(1-1.35*u)/(1+.32*u);}

 case 10:return std::abs(t)/std::sqrt(1+t*t);
 default:return (1-d)*curve(p,x,0,m==11)+d*curve(p,x,1,m==11);
 }
}
inline double shape(const V& p,double x){
 return drivenShape(p,x,driveScale(int(p[2]),p[7]*.01));
}
#include "DriveLevels.inc"
inline double driveTrim(int m,double d){
 if(m>=11||m==8)return 1;
 double u=clip(d)*100;int i=std::min(99,int(u));
 return driveLevels[m][i]+(u-i)*(driveLevels[m][i+1]-driveLevels[m][i]);
}
