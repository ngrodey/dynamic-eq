#include "Biquad.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
int main(){
    const double W = 2.0*kPi*220.0;
    for (int i=0;i<5;++i){
        double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*i); amp*=0.3; }
        printf("iso9-form i=%d s=%.4f", i, s);
        double s2=0; amp=0.3;
        for(int k=1;k<=4;++k){ s2+=amp*std::sin(2.0*kPi*220.0*k*(i/48000.0)); amp*=0.3; }
        printf("  direct-form=%.4f  sin(W*1*1)=%.6f\n", s2, std::sin(W*1.0*1));
    }
    return 0;
}
