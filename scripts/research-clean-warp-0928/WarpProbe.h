#pragma once
// Explicit research-only, never called from production unless injected in QA checkout.
namespace warpprobe {
void prepare(bool);
bool enabled() noexcept;
void resetCounts() noexcept;
void reportCounts(int scenario) noexcept;
float sample(int,float,double,double) noexcept;
void render(double*,const double*,const double*,const float*,const float*,double,double,int,float,float,float,float&,float&) noexcept;
}
