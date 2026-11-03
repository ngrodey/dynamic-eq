#include <cstdio>
#include <cmath>
#include <vector>
int main(){
    for (double f : {220.0, 440.0}) {
        std::vector<double> buf(1080);
        for (int i=0;i<1080;++i){
            double t=i/12000.0, s=0, amp=0.3;
            for(int k=1;k<=4;++k){ s+=amp*std::sin(2.0*M_PI*f*k*t); amp*=0.3; }
            buf[i]=s;
        }
        double r0=0; for(double v:buf) r0+=v*v;
        printf("f=%.0f:", f);
        for (int lag : {20,27,40,54,55,70,81,100,108,135}) {
            double s=0; for(int i=0;i<1080-lag;++i) s+=buf[i]*buf[i+lag];
            printf(" r(%d)=%.3f", lag, s/r0);
        }
        // also window-normalised: divide by sum over overlap only
        printf("\n");
    }
    return 0;
}
