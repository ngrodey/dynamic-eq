#include "Biquad.h"
#include "pvx.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
int main(){
    gDbg = 1;
    PitchVarX tr; tr.setSampleRate(48000.0);
    const double W = 2.0*kPi*220.0;
    double gTime = 0.0;
    for (int i=0;i<96000;++i){
        double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*(gTime+i/48000.0)); amp*=0.3; }
        tr.processSample(s); gTime += 1.0/48000.0;
    }
    printf("final freq=%.2f clarity=%.3f\n", tr.frequency(), tr.clarity());
    return 0;
}
