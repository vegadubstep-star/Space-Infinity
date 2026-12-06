#pragma once
// Frozen pre-4x diffusion reference for common-rate equivalence testing.
namespace legacyreference {
struct SamplePolish {
    std::array<std::array<float,1024>,2> delay{};unsigned write=0;std::array<float,2> tone{};float smear=0,dark=0;
    std::array<float,2> process(std::array<float,2> input,double sr,float smearTarget,float darkTarget) noexcept {
        const float smooth=float(1-std::exp(-1/(sr*.012)));smear+=smooth*(smearTarget-smear);dark+=smooth*(darkTarget-dark);
        const float coefficient=float(1-std::exp(-6.283185307179586*20000*std::exp2(-5*dark)/sr));
        for(int c=0;c<2;++c){const unsigned length=unsigned(std::clamp(sr*(c==0?.0031:.0047),2.0,1023.0)),read=(write+1024-length)&1023u;const float delayed=delay[size_t(c)][read],diffused=delayed-.55f*input[size_t(c)];delay[size_t(c)][write]=input[size_t(c)]+.55f*diffused;float x=input[size_t(c)]+smear*(diffused-input[size_t(c)]);tone[size_t(c)]+=coefficient*(x-tone[size_t(c)]);input[size_t(c)]=x+dark*(tone[size_t(c)]-x);}write=(write+1)&1023u;return input;
    }
};
}
