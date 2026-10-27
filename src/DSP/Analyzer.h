#pragma once
// Equinox Dynamic EQ — shared FFT spectrum analyzer engine.
// Radix-2 FFT with Hann window, fixed 2048-point frame, 50% overlap.
// Zero allocations in the audio path: all buffers preallocated at init.
// Audio-thread safe handoff to the UI via double-buffered magnitude arrays
// and an atomic active-buffer index (single writer / single reader).

#include <array>
#include <atomic>
#include <cmath>
#include <cstring>

#include "Biquad.h"   // for eqx::kPi

namespace eqx {

class Analyzer {
public:
    static constexpr int   kFftSize   = 2048;
    static constexpr int   kNumBins   = kFftSize / 2;   // magnitude bins 0..N/2-1
    static constexpr float kFloorDb   = -120.0f;

    void init(double fs) {
        fs_ = fs;
        if (!tablesReady_) { buildTables(); tablesReady_ = true; }
        reset();
    }
    void setSampleRate(double fs) { fs_ = fs; reset(); }

    void reset() {
        ring_.fill(0.0f);   // WP1: clear the frame too, not just the write cursor
        fillPos_ = 0;
        magDb_[0].fill(kFloorDb);
        magDb_[1].fill(kFloorDb);
        active_.store(0, std::memory_order_relaxed);
    }

    // Audio path: feed a stereo block; FFT runs on every half-frame boundary.
    void process(const double* L, const double* R, int n) {
        // B1-WP1 (2026-10-27): true 50%-overlap sliding frame. The old wrap
        // (fillPos_ -> 0, no carry) left ring_[1024..2047] permanently zero, so
        // every analyze() saw [hop | zeros] — a half-amplitude frame under-reading
        // every level by a constant 6.02 dB (review/spectrum-range-review/
        // 02-analysis/root-cause.md; live probe: docs 03-dossiers/measurements.md).
        // New shape: the new hop lands in the UPPER half; analyze() sees the
        // complete chronological frame [previous hop | new hop]; then the frame
        // slides down. One 4 KB memmove per hop (~47 Hz @ 48 kHz), allocation-free.
        for (int i = 0; i < n; ++i) {
            ring_[kFftSize / 2 + fillPos_++] = 0.5f * (float(L[i]) + float(R[i]));   // mid channel
            if (fillPos_ >= kFftSize / 2) {                                          // 50% overlap hop
                fillPos_ = 0;
                analyze();
                std::memmove(ring_.data(), ring_.data() + kFftSize / 2,
                             (kFftSize / 2) * sizeof(float));                        // slide: newest hop -> history
            }
        }
    }

    // UI thread: magnitude snapshot (dB), bin i covers [i*fs/N, (i+1)*fs/N).
    const std::array<float, kNumBins>& magnitudesDb() const {
        return magDb_[active_.load(std::memory_order_relaxed)];
    }
    double binWidthHz() const { return fs_ / double(kFftSize); }
    double nyquistHz()  const { return fs_ * 0.5; }

    // Peak magnitude (dB) covering frequency f, ±1 bin neighborhood — used by
    // the display so a sine lands on its true frequency even between bins.
    float peakDbAt(double f) const {
        const auto& m = magnitudesDb();
        const int c = int(f / binWidthHz());
        if (c < 0) return kFloorDb;
        if (c >= kNumBins) return kFloorDb;
        float v = m[c];
        if (c > 0 && m[c - 1] > v) v = m[c - 1];
        if (c + 1 < kNumBins && m[c + 1] > v) v = m[c + 1];
        return v;
    }

    // WP-4a: live peak of the published snapshot — the highest dB any bin is
    // actually outputting. Feeds the display auto-range (EQDisplay WP-4b).
    // Linear scan over kNumBins on the UI thread (30 Hz timer): trivial.
    float currentPeakDb() const {
        const auto& m = magnitudesDb();
        float v = kFloorDb;
        for (float x : m) if (x > v) v = x;
        return v;
    }

private:
    double fs_ = 48000.0;
    bool tablesReady_ = false;

    std::array<float, kFftSize> ring_{};      // sliding input window
    std::array<float, kFftSize> re_{}, im_{}; // FFT scratch
    std::array<float, kFftSize> window_{};    // Hann
    std::array<int, kFftSize>   bitRev_{};    // bit-reversal permutation
    std::array<float, kFftSize / 2> twCos_{}, twSin_{}; // twiddles for max stage

    std::array<std::array<float, kNumBins>, 2> magDb_{};  // double buffer
    std::atomic<int> active_{0};
    int fillPos_ = 0;

    void buildTables() {
        // Hann window (periodic)
        for (int i = 0; i < kFftSize; ++i)
            window_[i] = 0.5f - 0.5f * std::cos(2.0f * float(kPi) * float(i) / float(kFftSize));
        // Bit-reversal
        for (int i = 0; i < kFftSize; ++i) {
            int r = 0;
            for (int b = 0; b < 11; ++b)          // log2(2048) = 11
                r = (r << 1) | ((i >> b) & 1);
            bitRev_[i] = r;
        }
        // Twiddles for the largest stage
        for (int i = 0; i < kFftSize / 2; ++i) {
            const double a = -2.0 * kPi * double(i) / double(kFftSize);
            twCos_[i] = float(std::cos(a));
            twSin_[i] = float(std::sin(a));
        }
    }

    void analyze() {
        // Load ring into scratch with window, in bit-reversed order.
        for (int i = 0; i < kFftSize; ++i) {
            re_[bitRev_[i]] = ring_[i] * window_[i];
            im_[bitRev_[i]] = 0.0f;
        }
        // Iterative radix-2 DIT FFT.
        for (int stage = 1; stage <= 11; ++stage) {
            const int half = 1 << (stage - 1);
            const int step = 1 << stage;
            const int twStep = kFftSize / step;
            for (int base = 0; base < kFftSize; base += step) {
                for (int k = 0; k < half; ++k) {
                    const int a = base + k, b = a + half;
                    const int t = k * twStep;
                    const float wr = twCos_[t], wi = twSin_[t];
                    const float xr = re_[b], xi = im_[b];
                    const float cr = xr * wr - xi * wi;
                    const float ci = xr * wi + xi * wr;
                    re_[b] = re_[a] - cr; im_[b] = im_[a] - ci;
                    re_[a] += cr;          im_[a] += ci;
                }
            }
        }
        // Magnitudes -> dB into the inactive buffer, then flip.
        // Hann coherent gain = 0.5 (window sum = N/2); one-sided FFT doubles.
        // Convention (B1-WP2a re-baseline 2026-10-27): a full-scale sine reads
        // 0 dBFS. The former "-6 dBFS (standard analyzer)" line was the signature
        // of the half-filled ring, not a property of norm=4/N (review/
        // spectrum-range-review/02-analysis/convention-propagation.md).
        const int next = 1 - active_.load(std::memory_order_relaxed);
        auto& out = magDb_[next];
        const float norm = 4.0f / float(kFftSize);   // Hann coherent gain 0.5
        for (int i = 0; i < kNumBins; ++i) {
            const float mag = std::sqrt(re_[i] * re_[i] + im_[i] * im_[i]) * norm;
            out[i] = mag > 1e-6f ? float(20.0 * std::log10(double(mag))) : kFloorDb;
        }
        active_.store(next, std::memory_order_relaxed);
    }
};

} // namespace eqx
