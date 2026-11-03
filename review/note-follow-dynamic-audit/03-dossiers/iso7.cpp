#include "Biquad.h"
#include "pvx.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
static double gTime = 0.0;
int main(){
    PitchVarX tr; tr.setSampleRate(48000.0);
    const double W = 2.0*kPi*220.0;
    long long dc = 0;
    auto rawAt=[&](long long i, double gt){ double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*(gt + i/48000.0)); amp*=0.3; } return s; };
    for (int i=0;i<4320;++i){
        double s = rawAt(dc, gTime);
        if (dc==0)  printf("raw[0]=%.4f\n", s);
        if (dc==1)  printf("raw[1]=%.4f\n", s);
        if (dc==480)printf("raw[480]=%.4f (expect 0.366)\n", s);
        if (dc==1076)printf("raw[1076..1079]=%.4f ", s);
        if (dc==1077)printf("%.4f ", rawAt(dc,gTime));
        if (dc==1078)printf("%.4f ", rawAt(dc,gTime));
        if (dc==1079)printf("%.4f (expect boxcar -0.291)\n", rawAt(dc,gTime));
        tr.processSample(s);
        ++dc;
        gTime += 1.0/48000.0;
    }
    printf("hist[0]=%.4f hist[1]=%.4f (expect 0.0256 0.0923)\n", tr.history_[0], tr.history_[1]);
    return 0;
}
