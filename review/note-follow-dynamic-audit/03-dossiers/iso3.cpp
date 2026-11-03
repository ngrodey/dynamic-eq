#include "Biquad.h"
#include <cstdio>
#include <cmath>
int main(){
    double fs=48000.0, f0=220.0;
    double H = 2.0*eqx::kPi*f0/fs;
    printf("H=%.6f\n", H);
    for (int i : {0, 1000, 10000, 47999}) {
        double a = std::sin(H * 1.0 * (0.0 + i/fs));
        double b = std::sin(2.0*eqx::kPi*f0*1.0*(0.0 + i/fs));
        printf("i=%d H-form=%.6f inline=%.6f\n", i, a, b);
    }
    return 0;
}
