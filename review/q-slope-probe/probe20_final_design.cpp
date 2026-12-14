// probe20_final_design.cpp — evidence probe for Kanban t_9d114a02
// ("EQ: dial range vs DSP range — spectral Q window collapses under the sigma
// clamp; shelf gain lost at 60/96 dB/oct").
//
// Self-contained replica of the shipped DSP (SpectralEngine.h buildBandSpectrum,
// kernelTapsFromSpectrum, evalBandResponseDbTaps, Biquad shelf1) — the mode-0
// replica MUST reproduce the documented ground truth (110 Hz Q4: peak 124.50 Hz,
// peak +6.650 dB, response@110 +6.506 dB; 100 Hz: 6.22 dB @f0, peak 121.5 Hz)
// before any candidate number is trusted.
//
// Candidates (spectral bell kernel, asym=1):
//   M0  shipped: sigma = clamp(raw, 6, 160), two-sided Hann Gaussian  (baseline)
//   A   blend cap:  raw > 160 -> one-sided exp-decay bell at sigma 160,
//       lam = smoothstep((raw-160)/200), two-sided part = clamp(6,160)
//   B   blend grow: one-sided decay sigma grows with raw (capped 480), ramp 200
//   C   grow + lam capped 0.85, ramp 480
//   D   grow, ramp 480, lam <= 1
// Blend zone active ONLY for raw sigma > 160 — every shipped kernel with
// raw <= 160 (all of Test 15, all 220..3900 rows of Test 16, all comb tests)
// stays bit-identical; quadratic t-calibration (|D0 + t B0| = G exactly) is
// used only where lam > 0 to keep the engagement law |H(k0)| = G for the
// phase-tilted blended kernel.
//
// Shelf candidates (1-pole accounting):
//   old: n = round(slope/6) sections at gain/n, chain TRUNCATED at 8  (shipped)
//   new: k = round(slope/6) pole-equivalents delivered as floor(k/2)
//        2-pole shelf sections (1-pole shelf squared = exact cascade) plus a
//        1-pole tail for odd k; slots = ceil(k/2) <= 8 for k <= 16 (slope 96);
//        per-slot gain = 2*G/k so plateau = G exactly at every slope.
#include <cstdio>
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>
using namespace std;
typedef complex<double> cd;
static const double kPi = 3.14159265358979323846;
static const double fs = 48000.0;

void fftInplace(vector<cd>& a, bool inv) {
    const int N = (int)a.size();
    for (int i = 1, j = 0; i < N; ++i) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) swap(a[i], a[j]);
    }
    for (int len = 2; len <= N; len <<= 1) {
        double ang = 2.0 * kPi / len * (inv ? 1.0 : -1.0);
        cd wlen(cos(ang), sin(ang));
        for (int i = 0; i < N; i += len) {
            cd w(1.0, 0.0);
            for (int k = 0; k < len / 2; ++k) {
                cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

double smoothstep01(double t) { t = clamp(t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

// mode 0 = shipped; modes 1..4 = blend candidates A..D
struct Cand { double ramp; double lamCap; double sig1Cap; };
static const Cand cands[4] = { {200.0, 1.00, 160.0}, {200.0, 1.00, 480.0}, {480.0, 0.85, 480.0}, {480.0, 1.00, 480.0} };

void buildSpec(int mode, double f0, double asym, double gainDb, double q, double fs, vector<cd>& H,
               double* rawOut = nullptr, double* lamOut = nullptr) {
    const int N = 1024, K = 512;
    const double f0c = clamp(f0, 20.0, fs * 0.499);
    const double a = clamp(asym, 0.25, 4.0);
    const double G = pow(10.0, gainDb / 20.0);
    const double raw = fs * clamp(q, 0.05, 36.0) / (2.0 * kPi * f0c);

    double lam = 0.0, sig1s = 0.0;
    double sigma = clamp(raw, 6.0, 160.0);           // two-sided sigma (shipped semantics)
    if (mode >= 1 && raw > 160.0) {
        const Cand& C = cands[mode - 1];
        lam = C.lamCap * smoothstep01((raw - 160.0) / C.ramp);
        sig1s = clamp(raw, 6.0, C.sig1Cap);
    }
    if (rawOut) *rawOut = raw;
    if (lamOut) *lamOut = lam;

    vector<double> bell(size_t(K), 0.0);
    double sum = 0.0;
    for (int n = 0; n < K; ++n) {
        const double x = double(n) - 256.0;
        const double s = x >= 0.0 ? sigma / a : sigma * a;
        const double w = 0.5 + 0.5 * cos(kPi * x / 256.0);
        const double two = exp(-0.5 * (x / s) * (x / s)) * cos(2.0 * kPi * f0c * x / fs) * w;
        double val = two;
        if (lam > 0.0) {
            const double one = (x >= 0.0)
                ? exp(-x / sig1s) * cos(2.0 * kPi * f0c * x / fs) * w : 0.0;
            val = (1.0 - lam) * two + lam * one;
        }
        bell[size_t(n)] = val;
        sum += bell[size_t(n)];
    }
    const double mean = sum / K;
    vector<cd> B(size_t(N), cd(0.0, 0.0));
    for (int n = 0; n < K; ++n) B[size_t(n)] = bell[size_t(n)] - mean;
    fftInplace(B, false);

    const int k0 = clamp(int(f0c * N / fs + 0.5), 1, N / 2);
    const double bmag = abs(B[size_t(k0)]);
    double t;
    if (lam <= 0.0) {
        t = bmag > 1e-12 ? (G - 1.0) / bmag : 0.0;                       // shipped (bit-identical)
    } else {
        const cd D0(cos(-2.0 * kPi * 256.0 * k0 / N), sin(-2.0 * kPi * 256.0 * k0 / N));
        const cd B0 = B[size_t(k0)];
        const double c = (conj(D0) * B0).real();
        const double bb = bmag * bmag;
        t = bb > 1e-18 ? (-c + sqrt(c * c + bb * (G * G - 1.0))) / bb : 0.0;
    }
    H.assign(size_t(N), cd(0.0, 0.0));
    for (int k = 0; k < N; ++k) {
        const double ang = -2.0 * kPi * 256.0 * k / N;
        H[size_t(k)] = cd(cos(ang), sin(ang)) + t * B[size_t(k)];
    }
}

vector<cd> tapsOf(const vector<cd>& H) {
    vector<cd> h = H; fftInplace(h, true);
    const double invN = 1.0 / (double)h.size();
    for (auto& v : h) v *= invN;
    return h;
}

double respDb(const vector<cd>& h, double f, double fs, double e) {   // exact evalBandResponseDbTaps replica
    const int N = (int)h.size();
    const double w = -2.0 * kPi * f / fs;
    const cd wp(cos(w), sin(w));
    cd ph(1.0, 0.0), acc(0.0, 0.0);
    for (int n = 0; n < N; ++n) {
        acc += h[size_t(n)] * ph; ph *= wp;
        if ((n & 255) == 255) { double m = abs(ph); if (m > 0.0) ph /= m; }
    }
    const double ang = 2.0 * kPi * f * double(N / 4) / fs;
    const cd r = acc * cd(cos(ang), sin(ang));
    const double ec = clamp(e, 0.0, 1.0);
    return 20.0 * log10(abs((1.0 - ec) + ec * r) + 1e-300);
}

pair<double,double> peakOf(const vector<cd>& h, double f0, double fs, double& peakDb) {
    const double lo = max(20.0, 0.5 * f0), hi = min(fs * 0.499, max(2.2 * f0, f0 + 3000.0));
    double bestF = lo, best = -1e9;
    for (double f = lo; f <= hi; f += 0.25) { double v = respDb(h, f, fs, 1.0); if (v > best) { best = v; bestF = f; } }
    peakDb = best; return { bestF, best };
}

double maxDelta(const vector<cd>& ha, const vector<cd>& hb, double f0, double fs) {
    const double lo = max(20.0, 0.5 * f0), hi = min(fs * 0.499, max(2.2 * f0, f0 + 3000.0));
    double m = 0.0;
    for (double f = lo; f <= hi; f += 0.5) m = max(m, fabs(respDb(ha, f, fs, 1.0) - respDb(hb, f, fs, 1.0)));
    return m;
}

double blendMinDb(const vector<cd>& h, double fs, double e) {
    double m = 1e9;
    for (double f = 20.0; f <= fs * 0.499; f += 1.0) m = min(m, respDb(h, f, fs, e));
    return m;
}

// ---------------- shelf replicas ----------------
struct Bi { double b0,b1,b2,a1,a2; };
Bi lowShelf1(double gainDb, double f0, double fs) {          // exact Biquad.h replica
    const double G = pow(10.0, gainDb / 20.0), t = tan(kPi * f0 / fs);
    const double q = (1.0 - G * t) / (1.0 + G * t);
    const double b0 = (1.0 + G * t) / (1.0 + t);
    return { b0, -b0 * q, 0.0, -(1.0 - t) / (1.0 + t), 0.0 };
}
Bi highShelf1(double gainDb, double f0, double fs) {
    const double G = pow(10.0, gainDb / 20.0), t = tan(kPi * f0 / fs);
    const double p = (1.0 - t) / (1.0 + t);
    const double b0 = G * (1.0 + t) / (1.0 + G * t);
    return { b0, -b0 * p, 0.0, -(1.0 - G * t) / (1.0 + G * t), 0.0 };
}
Bi sqShelf(const Bi& c) {   // (b0+b1 z^-1)^2 / (1+a1 z^-1)^2 == cascade of two identical 1-pole shelves
    return { c.b0*c.b0, 2.0*c.b0*c.b1, c.b1*c.b1, 2.0*c.a1, c.a1*c.a1 };
}
double chainMagDb(const vector<Bi>& ch, double f, double fs) {
    const double w = -2.0 * kPi * f / fs;
    const cd z1(cos(w), sin(w)), z2(z1 * z1);
    double acc = 0.0;
    for (const Bi& c : ch) {
        const cd num = cd(c.b0, 0.0) + cd(c.b1, 0.0) * z1 + cd(c.b2, 0.0) * z2;
        const cd den = cd(1.0, 0.0) + cd(c.a1, 0.0) * z1 + cd(c.a2, 0.0) * z2;
        acc += 20.0 * log10(abs(num / den));
    }
    return acc;
}

int main() {
    const double Gdial = 6.0;      // spectral test gain
    // ---------------- Section 0: replica ground-truth gate ----------------
    printf("=== SECTION 0: replica ground-truth gate (mode M0 = shipped) ===\n");
    {
        vector<cd> H; double raw, lam;
        buildSpec(0, 110.0, 1.0, Gdial, 4.0, fs, H, &raw, &lam);
        auto h = tapsOf(H);
        double pkDb; auto pk = peakOf(h, 110.0, fs, pkDb);
        double r110 = respDb(h, 110.0, fs, 1.0);
        printf("M0 110Hz Q4 raw_sigma=%.1f: peak %.2f Hz  peak %.3f dB  @110 %.3f dB  (want 124.50/6.650/6.506)\n",
               raw, pk.first, pk.second, r110);
        buildSpec(0, 100.0, 1.0, Gdial, 4.0, fs, H, &raw, &lam);
        h = tapsOf(H); pk = peakOf(h, 100.0, fs, pkDb);
        printf("M0 100Hz Q4: peak %.1f Hz  @100 %.2f dB  (want ~121.5/6.22)\n", pk.first, respDb(h, 100.0, fs, 1.0));
        buildSpec(0, 100.0, 1.0, Gdial, 36.0, fs, H, &raw, &lam);
        h = tapsOf(H); pk = peakOf(h, 100.0, fs, pkDb);
        printf("M0 100Hz Q36 raw_sigma=%.1f: peak %.1f Hz  @100 %.2f dB  (want 121.5/6.22 identical-to-Q4)\n",
               raw, pk.first, respDb(h, 100.0, fs, 1.0));
        buildSpec(0, 1000.0, 1.0, Gdial, 0.05, fs, H, &raw, &lam);
        h = tapsOf(H); pk = peakOf(h, 1000.0, fs, pkDb);
        printf("M0 1kHz Q0.05: peak %.1f Hz (+6.84-ish?)  (want 512.5)\n", pk.first);
    }

    // ---------------- Section 1: peak-safe sigma calibration (two-sided shipped kernels) ----------------
    printf("\n=== SECTION 1: peak offset vs sigma, two-sided kernels (find sigma* for +/-10%% peak window policy) ===\n");
    const double anchors[] = { 100, 110, 150, 220, 311, 440, 1000, 3200, 10000, 20000 };
    const double sigmas[]  = { 6, 8, 12, 16, 20, 24, 32, 48, 64, 96, 128, 160 };
    for (double f0 : anchors) {
        printf("f0=%6.0f:", f0);
        double sigStar = -1.0;
        for (double s : sigmas) {
            double q = s * 2.0 * kPi * f0 / fs;
            if (q > 36.0) continue;
            vector<cd> H; buildSpec(0, f0, 1.0, Gdial, clamp(q, 0.05, 36.0), fs, H);
            auto h = tapsOf(H); double pkDb; auto pk = peakOf(h, f0, fs, pkDb);
            double off = 100.0 * (pk.first / f0 - 1.0);
            printf(" s=%3.0f off=%+6.1f%%", s, off);
            if (sigStar < 0.0 && fabs(off) <= 10.0) sigStar = s;
        }
        printf("   sigma*=%s%.1f -> qLo=%.3f\n", sigStar < 0 ? "NONE " : "", sigStar < 0 ? 0.0 : sigStar,
               sigStar < 0 ? 0.05 : clamp(sigStar * 2.0 * kPi * f0 / fs, 0.05, 36.0));
    }

    // ---------------- Section 2: candidate kernel matrix ----------------
    printf("\n=== SECTION 2: spectral candidates (mode lam, raw sigma, peak, @f0, delta vs window mid) ===\n");
    const double fq[] = { 100, 110, 1000, 10000 };
    for (double f0 : fq) {
        // candidate window floor: 0.05 below 150 Hz else max(q-live, peak-safe) — live floor = 6*2*pi*f0/fs... (12 pi f0/fs)
        double qLo = (f0 < 150.0) ? 0.05 : max(6.0, max(12.0 * kPi * f0 / fs, 22.0 * 2.0 * kPi * f0 / fs));
        qLo = min(qLo, 36.0);
        double qMid = sqrt(qLo * 36.0);
        const double qs[] = { 0.05, qLo, qMid, 4.0, 12.0, 20.94, 36.0 };
        for (int mode = 0; mode <= 4; ++mode) {
            const char* nm = mode == 0 ? "M0" : mode == 1 ? "A " : mode == 2 ? "B " : mode == 3 ? "C " : "D ";
            vector<cd> Hmid; buildSpec(mode, f0, 1.0, Gdial, qMid, fs, Hmid);
            auto hmid = tapsOf(Hmid);
            for (double q : qs) {
                vector<cd> H; double raw, lam;
                buildSpec(mode, f0, 1.0, Gdial, q, fs, H, &raw, &lam);
                auto h = tapsOf(H);
                double pkDb; auto pk = peakOf(h, f0, fs, pkDb);
                printf("%s f0=%5.0f Q=%6.2f raw=%7.1f lam=%.2f peak=%7.1fHz(%+6.1f%%) @f0=%+5.2fdB dQ=%.2fdB\n",
                       nm, f0, q, raw, lam, pk.first, 100.0 * (pk.first / f0 - 1.0),
                       respDb(h, f0, fs, 1.0), maxDelta(h, hmid, f0, fs));
            }
        }
    }

    // ---------------- Section 3: blend-zone safety guards ----------------
    printf("\n=== SECTION 3: blend-zone guards (tap tails, e=0.5 mute floor, far-tone deviation) ===\n");
    struct G { double f0, q; };
    const G gs[] = { {100,36}, {110,4}, {1000,36}, {220,4} };
    for (G g : gs) {
        for (int mode = 0; mode <= 4; ++mode) {
            if (mode == 0 && g.f0 >= 1000) continue;
            vector<cd> H; double raw, lam;
            buildSpec(mode, g.f0, 1.0, Gdial, g.q, fs, H, &raw, &lam);
            auto h = tapsOf(H);
            double tail480 = abs(h[480]), tail511 = abs(h[511]);
            printf("%s f0=%5.0f Q=%5.2f lam=%.2f: minTap512=%.3e tap480=%.3e muteMin(e=.5)=%+6.1fdB far@10x=%.2fdB\n",
                   mode==0?"M0":mode==1?"A ":mode==2?"B ":mode==3?"C ":"D ",
                   g.f0, g.q, lam, abs(h[511]), tail480, blendMinDb(h, fs, 0.5),
                   respDb(h, g.f0 * 10.0 > fs*0.49 ? g.f0*3.0 : g.f0*10.0, fs, 1.0));
        }
    }

    // ---------------- Section 4: shelf accounting old vs new ----------------
    printf("\n=== SECTION 4: shelf plateau at 125 Hz (LowShelf +12 dB fc 1 kHz) old vs new accounting ===\n");
    const double sf[] = {6,12,18,24,30,36,42,48,54,60,66,72,78,84,90,96};
    printf("%-4s | %-28s | %-30s\n", "oct", "OLD (shipped, truncate@8)", "NEW (2-pole slots, exact accounting)");
    for (double s : sf) {
        int n = max(1, (int)llround(s / 6.0));
        vector<Bi> oldc; vector<Bi> tmp;
        Bi c = lowShelf1(12.0 / n, 1000.0, fs);
        for (int i = 0; i < n; ++i) tmp.push_back(c);
        if ((int)tmp.size() > 8) tmp.resize(8);
        oldc = tmp;
        int k = n; int pairs = k / 2; int singles = k % 2;
        vector<Bi> newc;
        for (int i = 0; i < pairs; ++i) newc.push_back(sqShelf(lowShelf1(12.0 / k, 1000.0, fs)));
        if (singles) newc.push_back(lowShelf1(12.0 / k, 1000.0, fs));
        double po = chainMagDb(oldc, 125.0, fs), pn = chainMagDb(newc, 125.0, fs);
        printf("%4.0f | n=%2d slots=%d plateau=%+5.2f (want 12) | slots=%2d plateau=%+5.2f err=%+.2f\n",
               s, n, (int)oldc.size(), po, (int)newc.size(), pn, pn - 12.0);
    }
    printf("--- equivalence: new-vs-old chain identical for k<=8 (all existing pins safe) ---\n");
    {
        double worst = 0.0;
        const double fspts[] = {60,125,250,500,1000,2000,4000,10000,20000};
        for (int k = 1; k <= 8; ++k) {
            vector<Bi> a, b;
            Bi c = lowShelf1(12.0 / k, 1000.0, fs);
            for (int i = 0; i < k; ++i) a.push_back(c);
            for (int i = 0; i < k / 2; ++i) b.push_back(sqShelf(lowShelf1(12.0 / k, 1000.0, fs)));
            if (k % 2) b.push_back(lowShelf1(12.0 / k, 1000.0, fs));
            for (double f : fspts) worst = max(worst, fabs(chainMagDb(a, f, fs) - chainMagDb(b, f, fs)));
        }
        printf("worst |new-old| over k=1..8, f=60..20k: %.3e dB\n", worst);
    }
    printf("--- cut counts unchanged (regression ledger): n=ceil(slope/12) cap 8 ---\n");
    for (double s : {12.0,24.0,48.0,60.0,96.0,120.0}) {
        int n = (int)ceil(s / 12.0); if (n > 8) n = 8;
        printf("cut %3.0f -> %d sections\n", s, n);
    }
    return 0;
}
