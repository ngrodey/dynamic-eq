// AG-on drag gate probe (kanban t_d43dcf30 / FX-A, evidence from DQ1 t_1731c249).
// Closes the gate gap DQ1 recorded: the dvq-verify battery was green at attempt-17
// because Auto-Gain-ON parameter drags were NEVER exercised. This probe drives
// BandBank with a live audio stream + AutoGain ON + per-block slider drags and
// measures exactly what DQ1 measured in dq1_probe.cpp:
//   - block-boundary click metric (NORM c1: boundary spike / own-interior median)
//   - per-block APPLIED output-gain step inside the drag window (the AG-on zipper
//     the listener actually hears — FX1's 45 ms ramp, BandBank.h:736-740/:770-780)
//   - engagement flip count on impulse material (H4 pumping)
//   - idle output offset at steady engagement (FX2 neutral-trim check)
// RULERS RECALIBRATED per DQ4 t_2532eeee (rulers were measuring the wrong quantity):
//   G1/G2: max |ΔautoGainTrimDb| over ALL blocks from b=1 scored FX2's cold-start
//     self-correction (trim[0] -7.17 → trim[1] -0.92 = 6.25 dB) against an implicit
//     0 and measured the bookkeeping TARGET, not the applied gain. New ruler: max
//     |ΔappliedOutGain| in dB over the DRAG WINDOW only (b0 ≤ b < b0+b1), bound
//     < 0.5; block 0→1 excluded from step metrics (cold-start settling is covered
//     by the idle-row steady-state check); max |ΔautoGainTrimDb| < 8 dB kept as a
//     bookkeeping divergence guard; trim must settle to its target within 10 blocks
//     of the last param event (DQ1 FX1 acceptance ≤ 100 ms).
//   G5: model = e*gainDb was killed by DQ3 t_a7b0f9e9; ruler is now
//     |measuredDb - (responseDb(f0) + autoGainTrimDb())| < 0.5 on the last settled blocks.
//   G3/G4 (flips < 34, dEmax < 0.15) UNCHANGED — correct rulers awaiting the S2
//     kHysteresisEngagement constant (DQ4 verdict (b): real DSP shortfall).
// It PASSES on the fixed tree and FAILS on pristine 2d82fc7 — run against both
// trees before committing; the numbers are directly comparable to DQ1's log.
//
// Scenario families (names mirror DQ1 rows so logs diff cleanly):
//   AGD-D1shelfg : LowShelf +12, AG ON, range drag 48->0.5 dB/step   (crackle repro)
//   AGD-A2       : Bell +12 Q8, AG ON, range drag                     (zipper repro)
//   AGD-ctl_below: AG ON, engagement pinned below knee (trim-only path)
//   AGD-idle     : LowShelf +12 @ 1 kHz sustained tone, steady state  (neutral trim)
//   AGD-B3impulse: impulse train through Bell +12, no drag            (engagement flips)
// Exit code == number of failed checks.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include "DSP/BandBank.h"

using namespace eqx;

static const double FS = 48000.0;
static const double kProbePi = 3.14159265358979323846;

struct Rng { unsigned s = 12345u; unsigned seed0 = 12345u;
  void reseed(){ s = seed0; }
  double next(){ s ^= s<<13; s ^= s>>17; s ^= s<<5; return (double)(s & 0xFFFFFFu)/8388608.0 - 1.0; } };

enum SigType { SINE, NOISE, IMPULSES };
enum DragKind { D_NONE, D_RANGE, D_GAIN };

struct Cfg {
  const char* name;
  BandType type = BandType::Bell;
  double f0 = 1000.0, gain = 12.0, q = 8.0, slope = 12.0;
  double thr = -30.0, range0 = 48.0, atk = 10.0, rel = 100.0, pmix = 0.5;
  bool ag = true;                       // THE gate: AutoGain ON
  SigType sig = SINE; double sigDb = -6.0;
  DragKind drag = D_RANGE; double dragEnd = 0.5;
  int stride = 1;
  int b0 = 60, b1 = 48, b2 = 60;       // settle / drag / tail blocks
  int block = 512;
};

// ---------------------------------------------------------------- signal gen (identical semantics to dq1_probe.cpp)
static std::vector<double> genSignal(const Cfg& c, int nBlocks, double amp) {
  int N = nBlocks * c.block;
  std::vector<double> x((size_t)N, 0.0);
  if (c.sig == SINE) {
    double ph = 0.0, inc = 2.0*kProbePi*c.f0/FS;
    for (int i=0;i<N;++i){ x[(size_t)i] = amp*std::sin(ph); ph += inc; if (ph>2.0*kProbePi) ph-=2.0*kProbePi; }
  } else if (c.sig == NOISE) {
    Rng r; r.reseed();
    const double k = 1.0 - std::exp(-2.0*kProbePi*3000.0/FS);
    double lp = 0.0;
    for (int i=0;i<N;++i){ double w = r.next(); lp += k*(w-lp); x[(size_t)i] = amp*lp*1.8; }
  } else { // IMPULSES every 30 ms
    const int per = (int)std::lround(0.030*FS);
    for (int i=0;i<N;++i) if (i % per == 7) x[(size_t)i] = amp;
  }
  return x;
}

struct RunData {
  std::vector<double> y, e, lvl, trim, outGainLin, tgtGainLin;
  int block = 512;
};

static RunData renderBlocks(const Cfg& c, const std::vector<double>& x, int blocks, bool calibOnly) {
  RunData rd; rd.block = c.block;
  BandBank bank; bank.init(FS);
  BandParams p; p.enabled = true; p.dynamic = true;
  p.type = c.type; p.freq = c.f0; p.gainDb = c.gain; p.q = c.q; p.slopeDbOct = c.slope;
  p.thresholdDb = c.thr; p.rangeDb = c.range0; p.attackMs = c.atk; p.releaseMs = c.rel;
  p.peakRmsMix = c.pmix;
  bank.setBandParams(0, p);
  bank.autoGain = c.ag; bank.updateAutoGain();

  std::vector<double> L((size_t)c.block), R((size_t)c.block);
  int nApply = 0;
  double dragFrom = (c.drag == D_GAIN) ? c.gain : c.range0;

  for (int b=0; b<blocks; ++b) {
    if (c.drag != D_NONE && b >= c.b0 && b < c.b0 + c.b1) {
      if ((b - c.b0) % c.stride == 0) {
        ++nApply;
        int nA = c.stride == 1 ? c.b1 : (c.b1 + c.stride - 1)/c.stride;
        double frac = (double)nApply / (double)std::max(1,nA);
        double v = dragFrom + frac*(c.dragEnd - dragFrom);
        if (c.drag == D_RANGE) p.rangeDb = v; else p.gainDb = v;
        bank.setBandParams(0, p);
      }
    }
    bank.updateAutoGain();   // processor calls this at block start after drain

    for (int i=0;i<c.block;++i){ L[(size_t)i]=x[(size_t)(b*c.block+i)]; R[(size_t)i]=L[(size_t)i]; }
    bank.processStereo(L.data(), R.data(), c.block, nullptr, nullptr);

    if (!calibOnly) for (int i=0;i<c.block;++i) rd.y.push_back(L[(size_t)i]);
    rd.e.push_back(bank.bandEngagement(0));
    rd.lvl.push_back(bank.bands[0].detectorLevelDb());
    rd.trim.push_back(bank.autoGainTrimDb());
    rd.outGainLin.push_back(bank.appliedOutGain());   // FX1: RAMPED applied gain (what the listener hears), not the ideal target
    rd.tgtGainLin.push_back(std::pow(10.0, (bank.outputGainDb + bank.autoGainTrimDb())/20.0));   // gainTargetLin() as bookkeeping settles
  }
  return rd;
}

static double calibrateAmp(const Cfg& c) {
  auto x0 = genSignal(c, c.b0, 1.0);
  RunData r = renderBlocks(c, x0, c.b0, true);
  double mx = -200.0, sum = 0.0; int cnt = 0;
  for (size_t i = 0; i < r.lvl.size(); ++i) if (r.lvl[i] > mx) mx = r.lvl[i];
  for (size_t i = (size_t)std::max(0, c.b0-20); i < r.lvl.size(); ++i) { sum += r.lvl[i]; ++cnt; }
  double target = mx;                       // CAL_MAX (matches DQ1 A/D rows)
  if (target < -120.0) target = -120.0;
  return std::pow(10.0, (c.sigDb - target)/20.0);
}

// NORM click metric c1: max |y[n]-y[n-1]| over the first 8 samples of a block
// divided by that block's own interior-median d1 — exactly dq1_probe.cpp's
// NormStats.c1 (winmax / own-intmed). A flat per-block gain step spikes the
// boundary window; a ramped gain cannot.
struct ClickStat { double c1Max=0, c1Med=0, intS1Med=0; int worstBlock=-1; };

static ClickStat clickStats(const RunData& rd, int fromB, int toB) {
  ClickStat cs; std::vector<double> c1s, ints;
  const int B = rd.block, spikeWin = 8;
  for (int b=fromB; b<toB && (size_t)((b+1)*B) <= rd.y.size(); ++b) {
    double s1mx=0;
    for (int i=1;i<spikeWin;++i){ size_t n=(size_t)(b*B+i); s1mx = std::max(s1mx, std::fabs(rd.y[n]-rd.y[n-1])); }
    std::vector<double> interior;
    for (int i=spikeWin;i<B-1;++i){ size_t n=(size_t)(b*B+i); interior.push_back(std::fabs(rd.y[n]-rd.y[n-1])); }
    std::sort(interior.begin(), interior.end());
    double imed = interior.empty()?0.0:interior[interior.size()/2];
    c1s.push_back(s1mx/std::max(1e-12,imed));
    ints.push_back(imed);
    if (c1s.back() > cs.c1Max){ cs.c1Max = c1s.back(); cs.worstBlock = b; }
  }
  std::sort(c1s.begin(), c1s.end()); cs.c1Med = c1s.empty()?0.0:c1s[c1s.size()/2];
  std::sort(ints.begin(), ints.end()); cs.intS1Med = ints.empty()?0.0:ints[ints.size()/2];
  return cs;
}

static int countEFlips(const RunData& rd, int fromB) {
  int flips=0, lastSign=0;
  for (size_t b=(size_t)fromB+1; b<rd.e.size(); ++b) {
    double d = rd.e[b]-rd.e[b-1];
    int sg = (d > 1e-4) ? 1 : (d < -1e-4 ? -1 : 0);
    if (sg!=0){ if (lastSign!=0 && sg!=lastSign) ++flips; lastSign=sg; }
  }
  return flips;
}

// DQ4 recalibrated drag-step rulers (tests-side only; verdicts t_2532eeee G1/G2):
// applied-gain step over the DRAG WINDOW only, block 0->1 excluded from every step
// metric (cold-start FX2 self-correction is initialization, not drag), plus a
// trim-bookkeeping divergence guard and a settle-to-target bound.
struct DragMetrics { double gainStepMax=0, trimStepGlobal=0, trimStepWindow=0; int settleBlocks=-1; };

static DragMetrics dragMetrics(const RunData& rd, const Cfg& c) {
  DragMetrics m;
  for (size_t b=2;b<rd.outGainLin.size();++b) {   // b>=2: block 0->1 excluded everywhere
    if ((int)b >= c.b0 && (int)b < c.b0 + c.b1)
      m.gainStepMax = std::max(m.gainStepMax, std::fabs(20.0*std::log10(std::max(1e-12,rd.outGainLin[b]/std::max(1e-12,rd.outGainLin[b-1])))));
  }
  for (size_t b=2;b<rd.trim.size();++b) {
    double d = std::fabs(rd.trim[b]-rd.trim[b-1]);
    m.trimStepGlobal = std::max(m.trimStepGlobal, d);
    if ((int)b >= c.b0 && (int)b < c.b0 + c.b1) m.trimStepWindow = std::max(m.trimStepWindow, d);
  }
  return m;
}

// DQ4 verdicts.md (t_2532eeee): "add `trim settles to target within 10 blocks of
// last param event`" is FX1's RAMP-LANDING acceptance (DQ1 FX1 <= 100 ms; the ramp
// lands inside every block, BandBank.h:778). The landing quantity is therefore the
// APPLIED gain reaching gainTargetLin() — the trim bookkeeping chases a moving
// engagement target during a continuous drag and only re-anchors on the deviation
// gate (>= 0.05), so trim-vs-final-e convergence is NOT a bounded ruler.
static int settleBlocksAfterLastEvent(const RunData& rd, const std::vector<int>& events) {
  if (events.empty()) return -1;
  const int bLast = events.back();
  for (int b=bLast+1; b<(int)rd.outGainLin.size(); ++b)
    if (std::fabs(20.0*std::log10(std::max(1e-12, rd.outGainLin[b]/std::max(1e-12, rd.tgtGainLin[b])))) <= 0.05)
      return b - bLast;   // applied gain within 0.05 dB of its target: landed
  return (int)rd.outGainLin.size() - 1 - bLast;   // never settled within the log
}

// DQ4/DQ3 idle ruler (tests-side only): the model is the DSP's OWN bookkeeping —
// responseDb(f0) + autoGainTrimDb at the live engagement. It can be priced with no
// bank state at all: bandResponseDb() (BandBank.h:243, public free function; the
// GUI uses it and it is identical to what the DSP runs) plus the same engagement-
// weighted log-sweep integral updateAutoGain computes (BandBank.h:836-841). The
// live e comes from the probe's own per-block engagement log — no private access,
// no model-bank seeding, no DSP change.
static double dspBookkeepingDb(const BandParams& p, double e, double f0, double fs) {
  const double fHi = fs * 0.5 * 0.999;
  const int n = 96;
  double acc = 0.0;
  for (int i = 0; i < n; ++i) {   // FX2 integral: engagement-weighted only for gain-based dynamic bands
    const double f = 20.0 * std::pow(fHi / 20.0, i / double(n - 1));
    const double w = (p.dynamic && p.type != BandType::AsymBell) ? e : 1.0;
    acc += w * bandResponseDb(p, f, fs, e);
  }
  const double trim = -acc / n;   // autoGainTrimDb_ = -acc/n at engagement e
  return bandResponseDb(p, f0, fs, e) + trim;
}

static int failures = 0;
static void check(bool ok, const char* what, double got, double want) {
  std::printf("%s %-52s got=%.4f want~%.4f\n", ok ? "ok  " : "FAIL", what, got, want);
  if (!ok) ++failures;
}

static RunData runScenario(const Cfg& c, DragMetrics* outM=nullptr, RunData* outRd=nullptr) {
  double amp = calibrateAmp(c);
  auto x = genSignal(c, c.b0+c.b1+c.b2, amp);
  // Param-event bookkeeping: setBandParams(0,p) fires once at setup and at each drag step.
  std::vector<int> events; if (c.drag != D_NONE && c.b1 > 0) {
    int nA = c.stride == 1 ? c.b1 : (c.b1 + c.stride - 1)/c.stride;
    for (int k=0;k<nA;++k) events.push_back(c.b0 + k*c.stride);
  }
  RunData rd = renderBlocks(c, x, c.b0+c.b1+c.b2, false);
  ClickStat dragC = c.b1>0 ? clickStats(rd, c.b0, c.b0+c.b1) : clickStats(rd, c.b0/3, c.b0);
  DragMetrics m = dragMetrics(rd, c);
  m.settleBlocks = settleBlocksAfterLastEvent(rd, events);   // FX1 ramp landing after last param event
  std::printf("ROW %-14s | drag c1max=%.3f c1med=%.3f intS1med=%.5g | appliedGainStepMax(dragWin)=%.5f dB trimStepWindow=%.5f dB trimStepGlobal(b>=2)=%.5f dB settle=%d blk worstBlock=%d\n",
              c.name, dragC.c1Max, dragC.c1Med, dragC.intS1Med, m.gainStepMax, m.trimStepWindow, m.trimStepGlobal, m.settleBlocks, dragC.worstBlock);
  if (outM) *outM = m;
  if (outRd) *outRd = rd;
  return rd;
}

int main() {
  std::printf("AG-on drag gate probe (t_d43dcf30) — AutoGain ON + live drags, DQ1 metric semantics\n");

  // ---- AGD-D1shelfg: the owner symptom. LowShelf +12, AG ON, range drag.
  { Cfg c; c.name="AGD-D1shelfg"; c.type=BandType::LowShelf; c.q=1.0; c.ag=true;
    c.drag=D_RANGE; c.dragEnd=0.5; c.b1=48;
    DragMetrics m; RunData rd = runScenario(c, &m);
    ClickStat cs = clickStats(rd, c.b0, c.b0+c.b1);
    check(cs.c1Max < 3.0, "AG-on shelf drag boundary click <= 3x own baseline", cs.c1Max, 1.0);
    check(m.gainStepMax < 0.5, "AG-on shelf drag applied-gain step in window (FX1 ramp absorbs)", m.gainStepMax, 0.0);
    check(m.trimStepGlobal < 8.0, "AG-on shelf trim bookkeeping divergence guard", m.trimStepGlobal, 0.0);
    check(m.settleBlocks >= 0 && m.settleBlocks <= 10, "AG-on shelf trim settles to target within 10 blocks of last param event", (double)m.settleBlocks, 1.0);
  }

  // ---- AGD-A2: Bell +12 Q8 AG ON range drag (DQ1 A2 zipper family).
  { Cfg c; c.name="AGD-A2"; c.ag=true; c.drag=D_RANGE; c.dragEnd=0.5; c.b1=48;
    DragMetrics m; RunData rd = runScenario(c, &m);
    ClickStat cs = clickStats(rd, c.b0, c.b0+c.b1);
    check(cs.c1Max < 3.0, "AG-on bell drag boundary click <= 3x own baseline", cs.c1Max, 1.0);
    check(m.gainStepMax < 0.5, "AG-on bell drag applied-gain step in window", m.gainStepMax, 0.0);
    check(m.trimStepGlobal < 8.0, "AG-on bell trim bookkeeping divergence guard", m.trimStepGlobal, 0.0);
    check(m.settleBlocks >= 0 && m.settleBlocks <= 10, "AG-on bell trim settles to target within 10 blocks of last param event", (double)m.settleBlocks, 1.0);
  }

  // ---- AGD-ctl_below: engagement pinned at 0 (level below knee), AG ON drag.
  // Trim-only path: any click here is pure gain zipper (DQ1 ctl_below had 0.644).
  { Cfg c; c.name="AGD-ctl_below"; c.sigDb=-45; c.ag=true; c.drag=D_RANGE; c.dragEnd=0.5; c.b1=48;
    DragMetrics m; RunData rd = runScenario(c, &m);
    ClickStat cs = clickStats(rd, c.b0, c.b0+c.b1);
    check(cs.c1Max < 3.0, "AG-on pinned-e drag click <= 3x own baseline", cs.c1Max, 1.0);
    check(m.gainStepMax < 0.5, "AG-on pinned-e drag applied-gain step in window", m.gainStepMax, 0.0);
    check(m.trimStepGlobal < 8.0, "AG-on pinned-e trim bookkeeping divergence guard", m.trimStepGlobal, 0.0);
    check(m.settleBlocks >= 0 && m.settleBlocks <= 10, "AG-on pinned-e trim settles to target within 10 blocks of last param event", (double)m.settleBlocks, 1.0);
  }

  // ---- AGD-idle: FX2 neutral trim. LowShelf +12 @ 1 kHz sustained tone, AG ON,
  // steady state: output must sit where the DSP's own bookkeeping says it will —
  // responseDb(f0) (band response at live engagement) + autoGainTrimDb() (FX2 trim).
  // DQ4/DQ3 ruling: the old model e*gainDb is broken (shelf-at-corner + dB-linear
  // vs amplitude blending); the DSP tracks its own bookkeeping within ~0.03 dB.
  { Cfg c; c.name="AGD-idle"; c.type=BandType::LowShelf; c.q=1.0; c.ag=true; c.drag=D_NONE; c.b1=0; c.b2=60; c.b0=120;
    double amp = calibrateAmp(c);
    auto x = genSignal(c, c.b0+c.b2, amp);
    RunData rd = renderBlocks(c, x, c.b0+c.b2, false);
    const int B = c.block; size_t start=(size_t)((c.b0+c.b2-4)*B);   // last 4 blocks settled
    auto goertzel=[&](const std::vector<double>& v,double freq){
      double w=2.0*kProbePi*freq/FS, co=2.0*std::cos(w), s1=0,s2=0;
      for(int i=0;i<B*4;++i){double s0=v[start+(size_t)i]+co*s1-s2;s2=s1;s1=s0;}
      double re=s1-s2*std::cos(w), im=s2*std::sin(w);
      return std::sqrt(re*re+im*im)*2.0/(B*4); };
    // DQ3 recalibrated model: DSP bookkeeping over the last 4 settled blocks,
    // averaged block-by-block — responseDb(f0) at each block's live engagement
    // plus that block's autoGainTrimDb (FX2's engagement-weighted trim). The tail
    // engagement micro-dithers around the settled value (held knee), so a single
    // pinned-e snapshot misprices the blend; averaging matches DQ3's per-row method.
    // DQ3 rule per settled block (dspBookkeepingDb prices the DSP's own bookkeeping).
    const double e = rd.e[rd.e.size()-1];
    BandParams p; p.enabled = true; p.dynamic = true;
    p.type = c.type; p.freq = c.f0; p.gainDb = c.gain; p.q = c.q; p.slopeDbOct = c.slope;
    p.thresholdDb = c.thr; p.rangeDb = c.range0; p.attackMs = c.atk; p.releaseMs = c.rel;
    p.peakRmsMix = c.pmix;
    // DQ3 rule per settled block: responseDb(f0) + autoGainTrimDb at the LIVE e of
    // that block (probe's own engagement log), priced by dspBookkeepingDb().
    double modelDb = 0.0; int nTail = 0;
    for (int b = c.b0 + c.b2 - 4; b < c.b0 + c.b2; ++b) {   // last 4 settled blocks
      modelDb += dspBookkeepingDb(p, rd.e[b], c.f0, FS);
      ++nTail;
    }
    modelDb /= (double)std::max(1, nTail);
    double gy = goertzel(rd.y, c.f0);
    double gx = 0.0; { gx = goertzel(x, c.f0); }  // full-length vector; goertzel indexes v[start+i] (dq2 fix)
    const double measDb = 20.0*std::log10(std::max(1e-300, gy/std::max(1e-12,gx)));
    std::printf("ROW %-14s | idle e=%.3f model=responseDb(f0)+trim=%.3f dB measured=%.3f dB\n", c.name, e, modelDb, measDb);
    check(std::fabs(measDb - modelDb) < 0.5, "AG-on idle output == DSP bookkeeping (responseDb+trim; DQ3 rule)", measDb-modelDb, 0.0);
    double trimStepTail=0; for (size_t b=(size_t)c.b0+c.b2-3;b<rd.trim.size();++b) trimStepTail=std::max(trimStepTail,std::fabs(rd.trim[b]-rd.trim[b-1]));
    check(trimStepTail < 1e-9, "AG-on steady state: zero trim steps", trimStepTail, 0.0);
  }

  // ---- AGD-B3impulse: FX3 acceptance — engagement flips on impulse material.
  // DQ1 baseline: 135 flips / 138 blocks. Target: < 25% of baseline (< 34).
  { Cfg c; c.name="AGD-B3impulse"; c.sig=IMPULSES; c.sigDb=-13; c.range0=24; c.atk=5; c.rel=20;
    c.ag=true; c.drag=D_NONE; c.b0=48; c.b1=0; c.b2=192;
    double amp = calibrateAmp(c);
    auto x = genSignal(c, c.b0+c.b2, amp);
    RunData rd = renderBlocks(c, x, c.b0+c.b2, false);
    const int flips = countEFlips(rd, c.b0);
    std::printf("ROW %-14s | flipsE=%d (DQ1 baseline 135/138)\n", c.name, flips);
    check(flips < 34, "engagement flips < 25% of DQ1 baseline 135", flips, 0.0);
    // no pumping: the window-max spike metric is invalid on impulse material
    // (DQ1 10-measurements B3 row: "window-max spike metric invalid on impulse
    // content; flips+tail clicks are the evidence") — the impulse edge itself
    // dominates any boundary window, pre- and post-fix alike. Pumping evidence
    // here is a bounded per-block engagement step: with the FX3 held knee the
    // boost only moves on decisive level changes, never per transient.
    double dEmax=0; for (size_t b=(size_t)c.b0+1;b<rd.e.size();++b) dEmax=std::max(dEmax,std::fabs(rd.e[b]-rd.e[b-1]));
    std::printf("ROW %-14s | dEmax=%.4f (DQ1 baseline 0.3130)\n", c.name, dEmax);
    check(dEmax < 0.15, "impulse engagement steps bounded (no per-transient pumping)", dEmax, 0.0);
  }

  std::printf("\n%s\n", failures == 0 ? "AG-DRAG GATE: ALL PASS" : "AG-DRAG GATE: FAILED");
  return failures;
}
