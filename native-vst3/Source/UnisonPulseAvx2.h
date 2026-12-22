#pragma once
// Capability check is called during processor construction, never lazily on audio.
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderPulseAvx2(double& phase,double* extras,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double rate,double detuneOffset,
                   float edgeAmount,float stackLevel,float width,bool clean,float& raw,float& rawSide) noexcept;
#endif
}
