#include "Biquad.h"
#include "PitchTracker.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
static double gTime = 0.0;
int main(){
    PitchTracker tr; tr.setSampleRate(48000.0);
    const double W = 2.0*kPi*220.0;
    for (int i=0;i<48000;++i){
        double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*i); amp*=0.3; }
        tr.processSample(s);
        gTime += 1.0/48000.0;
    }
    printf("REAL PitchTracker 220 4-part -> %.2f\n", tr.frequency());
    return 0;
}
