#include "Biquad.h"
#include "PitchTracker.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
int main(){
    PitchTracker tr; tr.setSampleRate(48000.0);
    double g=0;
    for(int i=0;i<48000;++i){
        double s=0, amp=0.3;
        double H=2.0*kPi*220.0/48000.0;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(H*k*(g+i/48000.0)); amp*=0.3; }
        tr.processSample(s);
    }
    printf("REAL tracker 4-part 220 -> %.2f\n", tr.frequency());
    return 0;
}
