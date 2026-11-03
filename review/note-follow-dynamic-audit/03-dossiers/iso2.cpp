#include "Biquad.h"
#include "PitchTracker.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace eqx;
int main(){
    // direct downsample check: boxcar-4 a 220Hz 4-part saw, print history
    double g=0;
    std::vector<double> hist(1080,0.0);
    int wp=0, dp=0; double acc=0;
    double H=2.0*kPi*220.0/48000.0;
    for(int i=0;i<48000;++i){
        double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(2.0*kPi*220.0*k*(i/48000.0)); amp*=0.3; }
        acc+=s;
        if(++dp>=4){ dp=0; hist[wp]=acc/4; acc=0; wp=(wp+1)%1080; }
    }
    printf("history[0..11]:");
    for(int i=0;i<12;++i) printf(" %.4f", hist[i]);
    printf("\nhist[500..511]:");
    for(int i=500;i<512;++i) printf(" %.4f", hist[i]);
    double mn=1e9,mx=-1e9; for(double v:hist){ if(v<mn)mn=v; if(v>mx)mx=v; }
    printf("\nmin=%.4f max=%.4f\n", mn, mx);
    return 0;
}
