#include "Biquad.h"
#include "pvx.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace eqx;
static double gTime = 0.0;
int main(){
    PitchVarX tr; tr.setSampleRate(48000.0);
    const double W = 2.0*kPi*220.0;
    auto rawAt=[&](long long i){ double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*(i/48000.0)); amp*=0.3; } return s; };
    // ground-truth boxcar-4 of the SAME rawAt, computed independently
    std::vector<double> h(1080);
    for (int d=0;d<1080;++d){ double a=0; for(int m=0;m<4;++m) a+=rawAt((long long)d*4+m); h[d]=a/4.0; }
    // feed exactly 4320 raw samples into the tracker
    for (long long i=0;i<4320;++i) tr.processSample(rawAt(i));
    // now compare tracker history (1080 entries) to ground truth h
    printf("h[1]=%.4f hist[1]=%.4f | h[2]=%.4f hist[2]=%.4f | h[54]=%.4f hist[54]=%.4f\n",
        h[1],tr.history_[1],h[2],tr.history_[2],h[54],tr.history_[54]);
    double maxd=0; for(int d=0;d<1080;++d){ double dd=std::fabs(tr.history_[d]-h[d]); if(dd>maxd){maxd=dd;} }
    printf("max |hist-h| over 1080 = %.4f\n", maxd);
    return 0;
}
