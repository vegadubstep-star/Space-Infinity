#pragma once
#include <cmath>
#include <limits>
namespace infinity::gin0928::control {
struct Anchor {
    double key=std::numeric_limits<double>::quiet_NaN(),value=1.;
    // Re-anchor to actual exponent; never accumulate approximation drift.
    float ratio(float exponent) noexcept {
        const double d=double(exponent)-key;
        if(!(std::abs(d)<=.03125)) {
            key=exponent;value=std::exp2(double(exponent));return float(value);
        }
        const double x=d*.693147180559945309417232121458;
        return float(value*(1+x*(1+x*(.5+x*(1./6+x*(1./24+x/120))))));
    }
};
struct LifeSine {
    double anchor=std::numeric_limits<double>::quiet_NaN(),si=0.,co=1.;
    // Exact current phase is evaluated at every sample, including boundary
    // wrap or a calibration discontinuity. Small-angle addition is bounded.
    double sine(double angle) noexcept {
        const double d=angle-anchor;
        if(!(std::abs(d)<=.015625)) {
            anchor=angle;si=std::sin(angle);co=std::cos(angle);return si;
        }
        const double d2=d*d;
        const double s=d*(1+d2*(-1./6+d2/120));
        const double c=1+d2*(-.5+d2/24);
        return si*c+co*s;
    }
};
}
