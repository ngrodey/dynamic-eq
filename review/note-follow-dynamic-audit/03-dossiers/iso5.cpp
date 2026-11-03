#include "Biquad.h"
#include "pvx.h"
#include <cstdio>
#include <cmath>
using namespace eqx;
static double gTime = 0.0;
int main(){
    PitchVarX tr; tr.setSampleRate(48000.0);
    const double W = 2.0*kPi*220.0;
    int shown = 0;
    for (int i=0;i<48000;++i){
        double s=0, amp=0.3;
        for(int k=1;k<=4;++k){ s+=amp*std::sin(W*k*(gTime+i/48000.0)); amp*=0.3; }
        tr.processSample(s);
        gTime += 1.0/48000.0;
        if (tr.frameCount_==0 && shown<2 && i>1079*4){
            ++shown;
            int cross=0; auto& fb = tr.frameBuf_; int N=tr.frameSize_;
            for(int j=1;j<N;++j) if((fb[j-1]<0.0)!=(fb[j]<0.0)) ++cross;
            printf("frame%d zero-cross=%d (~%.1f Hz) buf[0..11]:", shown, cross, cross*0.5*tr.downsampleRate_/N);
            for(int j=0;j<12;++j) printf(" %.4f", fb[j]);
            double r0=0; for(int j=0;j<N;++j) r0+=fb[j]*fb[j];
            printf("\n  r(27)=%.3f r(54)=%.3f r(55)=%.3f freq=%.2f\n",
                   [&]{double s=0;for(int j=0;j<N-27;++j)s+=fb[j]*fb[j+27];return s/r0;}(),
                   [&]{double s=0;for(int j=0;j<N-54;++j)s+=fb[j]*fb[j+54];return s/r0;}(),
                   [&]{double s=0;for(int j=0;j<N-55;++j)s+=fb[j]*fb[j+55];return s/r0;}(),
                   tr.frequency());
        }
    }
    printf("writePos=%d frameCount=%d downPhase=%d histSize=%d\n", tr.writePos_, tr.frameCount_, tr.downPhase_, (int)tr.history_.size());
    for (int j : {0,1,2,119,120,121,540,1078,1079,1080,1081,2159}) printf("  hist[%d]=%.4f\n", j, tr.history_[j]);
    int zc=0; for(size_t j=1;j<tr.history_.size();++j) if((tr.history_[j-1]<0.0)!=(tr.history_[j]<0.0)) ++zc;
    printf("history zero-cross=%d; freq=%.2f\n", zc, tr.frequency());
    return 0;
}
