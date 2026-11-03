#include "Biquad.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace eqx;
static double gTime = 0.0;
int main(){
    std::vector<double> h(1080);
    const double W = 2.0*kPi*220.0;
    // boxcar-4 decimate 4320 raw samples -> 1080 at 12k, same loop as tracker
    for (int d=0; d<1080; ++d){
        double acc=0;
        for (int m=0;m<4;++m){
            long long i = (long long)d*4 + m;
            double s=0, amp=0.3;
            for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*(gTime + i/48000.0)); amp*=0.3; }
            acc += s;
        }
        h[d]=acc/4.0;
    }
    gTime += 4320/48000.0;
    printf("h[0]=%.4f h[120]=%.4f h[540]=%.4f h[1078]=%.4f\n", h[0], h[120], h[540], h[1078]);
    int zc=0; for(size_t j=1;j<h.size();++j) if((h[j-1]<0.0)!=(h[j]<0.0)) ++zc;
    printf("decimated history zero-cross=%d (~%.1f Hz)\n", zc, zc*0.5*12000.0/h.size());
    double r0=0; for(double v:h) r0+=v*v;
    for (int lag : {13,27,54,55,81,108}) { double s=0; for(int j=0;j<1080-lag;++j) s+=h[j]*h[j+lag]; printf(" r(%d)=%.3f", lag, s/r0); }
    printf("\n");
    return 0;
}
