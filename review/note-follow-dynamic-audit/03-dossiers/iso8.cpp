#include "Biquad.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
int main(){
    double W1 = 2.0*kPi*220.0;
    printf("kPi=%.10f  W1=%.6f\n", kPi, W1);
    double gTime=0; for(int i=0;i<480;++i) gTime += 1.0/48000.0;
    printf("gTime(480 iters)=%.12f exact=%.12f\n", gTime, 480/48000.0);
    double ph1 = W1*(gTime + 480/48000.0);
    double ph2 = W1*(480/48000.0 + 480/48000.0);
    printf("phase1=%.6f phase2=%.6f\n", ph1, ph2);
    auto raw=[&](double W, double ph){ double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W==0?ph:ph); amp*=0.3; } return s; };
    // correct multi-harmonic sum at both phases
    auto full=[&](double t){ double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(2.0*kPi*220.0*k*t); amp*=0.3; } return s; };
    printf("raw(0.01)=%.4f raw(0.02)=%.4f\n", full(0.01), full(0.02));
    double g2=0; for(int i=0;i<960;++i) g2 += 1.0/48000.0;
    auto loopform=[&](int dc){ double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W1*k*(g2 + dc/48000.0)); amp*=0.3; } return s; };
    printf("loopform(dc=480, gTime=960iters)=%.4f\n", loopform(480));
    return 0;
}
