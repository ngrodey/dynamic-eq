// _c1b_slot_parity_probe.cpp — FIX-TP1 (t_551c6ca3) slot-parity unit probe.
// Grounds the DIAG-TP1 verdict (223dca6, review/evidence/_c1b_diag_tp1.md):
// with the acquire index fixed to s % kUiSlotBuffers, uiSlotAcquire/uiSlotTapsRef
// name EXACTLY the buffer publishUiTaps just wrote — for every seq 1..12 and all
// three wrap residues (s%3 == 0/1/2) — i.e. zero-copy taps bit-identical to the
// engine's live taps_ and metadata identical to kernelF0_. Under the shipped
// (s-1u)%3 reader this probe fails from the first publish onward (it names the
// second-newest buffer, and an empty never-written buffer at s==1), which is the
// AC-TP1 lag mechanism. Throwaway diagnostic; no product code touched.
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <cstdio>
#include <complex>
#include <vector>

#include "DSP/SpectralEngine.h"

static int g_fail = 0;

static void ok(const char* name, bool pass) {
    printf("%-6s %s\n", pass ? "ok" : "FAIL", name);
    if (!pass) ++g_fail;
}

int main() {
    eqx::SpectralEngine eng;
    eng.setSampleRate(48000.0);

    // One enabled band, track=2 (MIDI pitch) so retunes are deterministic and
    // forced by the probe, not by tracker cadence. dynamic=false keeps
    // engagement at 1.0 so the response is the pure kernel DTFT.
    eqx::SpectralEngine::BandCfg c{};
    c.enabled   = true;
    c.dynamic   = false;
    c.track     = 2;         // external pitch -> deterministic forced retunes
    c.sc        = 0;
    c.baseFreq  = 110.0;
    c.gainDb    = 6.0;
    c.q         = 4.0;
    c.asym      = 1.35;
    c.gateRange = 12.0;
    c.gate      = 0;
    eng.setBandConfig(0, c);

    double prevPeakDb = 0.0;
    unsigned checkedFresh = 0, wrapResidues[3] = {0, 0, 0};

    for (int step = 1; step <= 12; ++step) {
        // Forced retune: MIDI pitch jumps >0.4% log2 -> updateBands rebuilds
        // taps_ and publishes the slot (audio-thread semantics emulated here).
        const double hz = 110.0 * std::pow(1.07, step);   // ~7% steps: always retune, lag lands 7% off
        eng.setMidiPitch(0, hz);
        double in[1536], outL[1536], outR[1536];   // 3 hops: the engine's own lerp converges tracked_ onto midiHz_
        for (int i = 0; i < 1536; ++i) {
            const double t = double(i) / 48000.0;
            in[i] = 0.25 * std::sin(2.0 * M_PI * hz * t);    // drive at the new pitch
        }
        eng.process(in, in, outL, outR, 1536, nullptr, nullptr);

        const unsigned seq = eng.probeUiSeq(0);
        if (seq != static_cast<unsigned>(step)) {
            printf("       [diag] step %d: seq=%u (expected %d) — publish cadence off\n",
                   step, seq, step);
        }

        // 1) Zero-copy taps identity: slot ref == engine live taps_, bit-exact.
        const auto& slotTaps = eng.uiSlotTapsRef(0);
        const auto& liveTaps = eng.probeLiveTaps(0);
        bool tapsIdentical = slotTaps.size() == liveTaps.size() && !slotTaps.empty();
        if (tapsIdentical) {
            for (size_t i = 0; i < liveTaps.size(); ++i) {
                if (slotTaps[i] != liveTaps[i]) { tapsIdentical = false; break; }
            }
        }

        // 2) Metadata identity: acquired kernelF0Hz == engine kernelF0_.
        const auto slot = eng.uiSlotAcquire(0);
        const bool metaOk = (slot.kernelF0Hz == eng.probeKernelF0(0)) && (slot.seq == seq);

        // 3) Anchor sanity: DTFT peak of the acquired taps == the engine's OWN
        //    peak (kernelF0_ is not where the bell peaks — asym shifts it; the
        //    battery's AC-TP1 clause compares painted-vs-engine peaks on the
        //    same log grid, so the unit probe compares against the engine peak
        //    directly). A one-publish lag moves the acquired peak ~7% (0.10
        //    log2) to the LOW side; fresh reads coincide with the engine peak
        //    to within the 1.01x scan resolution (<0.014 log2).
        double peakDb = -999.0, peakF = 0.0;
        for (double f = 20.0; f < 15000.0; f *= 1.01) {   // ~700 log samples
            const double d = eqx::evalBandResponseDbTaps(slotTaps, f, 48000.0, 1.0);
            if (d > peakDb) { peakDb = d; peakF = f; }
        }
        double engPeakDb = -999.0, engPeakF = 0.0;
        for (double f = 20.0; f < 15000.0; f *= 1.01) {
            const double d = eqx::evalBandResponseDbTaps(eng.probeLiveTaps(0), f, 48000.0, 1.0);
            if (d > engPeakDb) { engPeakDb = d; engPeakF = f; }
        }
        const double dlog2 = std::log2(peakF / engPeakF);
        const bool anchorOk = std::fabs(dlog2) < 0.03 && std::fabs(peakDb - engPeakDb) < 0.05;

        char nm[160];
        snprintf(nm, sizeof nm, "seq=%u taps bit-identical to live taps_", seq);
        ok(nm, tapsIdentical);
        snprintf(nm, sizeof nm, "seq=%u metadata kernelF0Hz == engine", seq);
        ok(nm, metaOk);
        snprintf(nm, sizeof nm, "seq=%u acquired peak %.1f Hz @ %+.2f dB == engine peak %.1f Hz @ %+.2f dB",
                 seq, peakF, peakDb, engPeakF, engPeakDb);
        ok(nm, anchorOk);

        if (tapsIdentical && metaOk && anchorOk) {
            ++checkedFresh;
            wrapResidues[seq % 3u]++;
        }
        // Adjacent retunes must be different kernels (probe sanity).
        if (step > 1 && peakDb == prevPeakDb) {
            printf("       [diag] step %d: identical peak to previous step — taps not rebuilt?\n", step);
        }
        prevPeakDb = peakDb;
    }

    // All three buffer residues were exercised as the named (fresh) buffer.
    ok("all wrap residues s%3 in {0,1,2} exercised fresh",
       wrapResidues[0] > 0 && wrapResidues[1] > 0 && wrapResidues[2] > 0);

    printf("\n== RESULT: %d failed check(s) ==\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}
