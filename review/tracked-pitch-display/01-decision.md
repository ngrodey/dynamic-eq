# 01-decision — FV-PT-UX-1 design ruling: tracking-aware EQDisplay

Card: t_43435339 (board vst-development). Design-only card — this file specifies the
display behavior; implementation is routed to a follow-up `backend-engineer` card
after sign-off. Evidence IDs TP-E1..TP-E27 + TP-P1 refer to `02-grounding.md`
(machine-regenerated from pinned `f80fa4f`; re-anchor line numbers before patching
if the canvas lane moves `EQDisplay.cpp` first — CA8 hotspot convention).

## 1. What the owner sees today

The DSP provably rides the played melody (parent verdict: 5/5 notes, trackedPitch
error ≤0.03 Hz, convergence 0.09–0.24 s; TP-P1). The canvas never shows any of it:
every node, label, hit area, and the composite curve are built from the static
parked `bp.freq` (TP-E18..TP-E23), and the engagement scalar is a hardcoded `1.0`
for every non-dynamic band (TP-E18:413) — so during a gate-faded window the GUI
claims +6.48 dB where the measured audio applies 0.00 dB (TP-P1). The owner's
report — "the eq isn't adjusting to the pitch that is played" — is a display defect,
not an audio defect.

## 2. Defect decomposition (authoritative, re-verified at HEAD f80fa4f)

- **D1 — Kernel center is static.** The GUI AsymBell branch rebuilds the bell from
  `p.freq` only (TP-E8:244-267); the engine centers the same kernel at the tracked
  pitch (`kf = track>0 && tracked_>0 ? tracked_ : baseFreq`, TP-E5:482) and retunes
  when the center moves >4.8 cents per hop (TP-E5:483-484). `trackedUi` is published
  per block but consumed only for slider ranges (TP-E15, TP-E17). → curve + nodes frozen.
- **D2 — Engagement hardcoded 1.0 for non-dynamic bands.** TP-E18:413 draws every
  non-dynamic band at full engagement, including spectral gate bands; the engine
  multiplies engagement by `gateEngagement(tracked_, baseFreq, …)` and slews it at
  ~8 ms (TP-E2, TP-E3, TP-E5:491-493). → curve over-bright exactly where the gate fades.
- **D3 — Engagement ring gated on `bp.dynamic`.** Non-dynamic spectral bands with a
  fading gate show no engagement cue at all (TP-E22:553).
- **Lane correction to the parent row-8 text.** TP-P1 claims dynamic bands "use
  `bandEngagement(i)` — not the gate-multiplied scalar the engine applies
  (BandBank.h:366-368)". Re-verified at the pinned tree: `syncSpectralEngagement()`
  runs at the end of every `processStereo` block (TP-E12:781) and adopts the engine's
  gate-multiplied `appliedEng_` for every spectral band (TP-E10:514-515, TP-E13,
  TP-E4:411); the UI publish happens after it (TP-E15:321→325). So for **dynamic
  spectral bands the published value is already gate-aware**; the quantified +6.48 dB
  divergence comes from D2 (`:413` hardcoding non-dynamic spectral bands), and the
  BandBank.h:366-368 the row cites is the non-spectral FX3 path. The backend card
  must not "fix" the sync chain — it is correct.

## 3. Governing invariant (already in the codebase — this design restores it)

"evalBandResponseDb() evaluates the same expression the DSP convolves, so model,
audio and GUI curve are one formula" (TP-E1:120-121) and "the single source of truth
shared by the DSP bank and the GUI curve, so both show exactly the same response"
(TP-E7:101-102). D1/D2 are the two places the GUI path silently breaks that promise.
Every ruling below is an application of it, not a new principle.

## 4. Rulings

### TP-1 — Truth position is the node position
When a band tracks, the painted node IS where the bell currently is. The canvas must
display the engine's applied state (kernel center + applied engagement), read via the
existing published atomics `trackedUi` / `engagementUi` (TP-E15) — never re-derived
in UI code, never smoothed independently. The threading contract stays: "UI reads
only the atomics" (TP-E2:325-326).

### TP-2 — One `displayCenter` helper; mirrors the engine rule exactly
New single helper in `EQDisplay`:

```
double EQDisplay::displayCenter(int band, const eqx::BandParams& bp) const
// gate: bp.type == AsymBell && bp.track > 0   (shared isSpectralBellType predicate;
//       never a new ad-hoc type test — TC-2/CANVAS-WRITE PARITY lineage)
// body: trackedUi[band] > 0.0 ? trackedUi[band] : bp.freq
```

This mirrors SpectralEngine.h:482 (TP-E5) 1:1. `trackedUi == 0` (unvoiced decayed to
zero, TP-E26:402-403) falls back to parked — exactly like the engine. Every site that
currently reads `freqToX(bp.freq)` for a **truth-anchored** visual switches to
`freqToX(displayCenter(...))` (site list: TP-E19:120, TP-E20:173/188-190/197,
TP-E22:542, plus selection-numeral TP-E22:580 and hover/value labels). Hit-tests
follow their paint target (CD-4 paint/hit lineage). **Parked-anchored** visuals keep
`bp.freq` — see TP-8.

### TP-3 — The curve kernel is re-centered, not re-derived
In the composite-curve row gather (TP-E18:407-413), AsymBell rows copy their
`BandParams` and set `row.bp.freq = displayCenter(...)` before calling
`displayBandResponseDb`. The shared `eqx::bandResponseDb` then memoizes per center
(the KernelMemo key already includes `freq` — TP-E8:251/257), so GUI taps and engine
taps come from the same `buildBandSpectrum(kf, asym, gainDb, q, fs)` inputs (TP-E1,
TP-E5:485) → byte-equal kernels at equal state. The APVTS parameter `freq` is NEVER
written by the display — the copy is local; parked frequency remains the stored
identity (CA9 "Hz as identity" lineage: the title strip keeps showing the parked Hz).

### TP-4 — Engagement = the engine's applied engagement for every AsymBell band
Replace TP-E18:413 with: AsymBell → `engagementUi[i]` unconditionally (it is the
synced, gate-multiplied `appliedEng_` — §2 lane correction); other dynamic bands →
`engagementUi[i]` (unchanged); non-spectral static bands → `1.0` (unchanged).
Engagement ring (TP-E22:553): draw for AsymBell whenever `dynamic || gate != 0`,
scaled by `engagementUi` — the ring is the visual answer to "how hard is this bell
working on the current pitch?", which is exactly the `gateEngagement` semantics
(TP-E2:312-321). The threshold line/range column keeps its `bp.dynamic`-only gate
(threshold/range is detector semantics, not gate semantics).

### TP-5 — Parked identity renders as a ghost marker + tether (card requirement (c))
When `AsymBell && track > 0 && trackedUi > 0 && |log2(trackedUi / bp.freq)| > 0.004`
— the engine's own kernel-retune threshold (TP-E5:483-484), one canonical number for
"the bell has actually moved" — paint:
- **Ghost**: hollow circle at `freqToX(bp.freq)`, `dbToY(gainDb)`, band hue,
  alpha 0.35, stroke 1.0 px, diameter `kNodePaintDiameter × 0.8`.
- **Tether**: 1 px line, band hue alpha 0.4, ghost center → node center.
Ghost/tether are **decoration, not hit targets** (keeps gesture surface unchanged);
grabbing the node or the empty space still selects the band. Zero new strings —
CA5 31-string matrix untouched; wordless geometry per the t_4a283cc3 cue vocabulary
(veil vocabulary belongs to controls; canvas identity markers stay wordless).
When parked ≈ tracked (< threshold) or `track == 0`: no ghost, no tether — the band
is a normal static band visually.

### TP-6 — Drag semantics on a tracking band: truth does not follow the cursor; the parked anchor does
On `track > 0` AsymBell bands:
- **Gain axis unchanged**: node y follows the cursor (writes `gainDb`) — same as today.
- **Freq axis**: the cursor x writes the **parked** `freq` exactly as today
  (`dragStartFreq` semantics, TP-E23:707; CANVAS-WRITE PARITY CD-8: the freq write
  stays ungated for AsymBell). Visually, the **ghost follows the cursor** and the
  node stays at the tracked truth position; the stretched tether shows "you are
  moving the parked anchor / gate base; the bell rides the pitch" — which is what
  the engine actually does (kernel center stays tracked while a live pitch exists,
  TP-E5:482; parked feeds the gate base TP-E5:492).
- Non-tracking bands (`track == 0`, all non-spectral types): node follows the cursor
  on both axes — byte-for-byte current behavior.
- On release, all visuals are truth again within ≤2 paint ticks (≤66 ms).

Rejected alternatives (recorded, not adopted):
- Node-follows-cursor preview while held — would deliberately paint a center the
  engine is not applying, re-introducing the exact lie this card exists to remove.
- Disable freq drag on tracking bands — parked freq remains a live, meaningful write
  (gate base + unvoiced fallback); disabling would violate CANVAS-WRITE PARITY.

### TP-7 — No UI-side smoothing; the documented window is the engine's
The display shows atomics at the existing 30 Hz paint cadence (TP-E16:79). No new
slew, no new timer. Documented motion budget (all cited from code + parent
measurement):
- pitch adoption: relock snap for trusted frames >½ octave apart (TP-E26:388), else
  per-frame lerp with 0.06 s time constant on a 90 ms frame (TP-E26:389-397,
  TP-E25:34) → parent measured 0.09–0.24 s (TP-P1 metadata);
- kernel retune granularity: >4.8 cents per hop (TP-E5:483-484);
- engagement slew: ~8 ms time constant per hop (TP-E3:376);
- display latency: one 30 Hz paint tick ≈ 33 ms (TP-E16:79).
Unvoiced gaps: `trackedUi` itself decays ×0.92/frame toward parked (TP-E26:402) —
the node glides back automatically because the canvas mirrors the atomic, matching
the engine's own fallback (TP-E5:482). The acceptance bar's "within the documented
smoothing window" is defined as **node stable at the note's center ≤0.5 s after note
onset** (≥2× worst measured convergence + paint margin).

### TP-8 — Two visual families, keyed consistently
- **Truth-anchored** (keyed on `displayCenter`): composite curve kernel, node dot,
  Q ring geometry + Q drag math (TP-E20), engagement ring, selection ring + numeral
  (TP-E22:573-580), hover/value labels, `hitTestBand`/`hitTestQRing`.
- **Parked-anchored** (keyed on `bp.freq`): ghost marker, tether endpoint, threshold
  line + range column (TP-E21 — identity/gate-anchor semantics), `hitTestThresholdLine`,
  title-strip Hz readout (CA9 KEEP as signed off).
Each hit-test mirrors the paint target of its own family — no hit-test ever targets
an invisible position.

### TP-9 — Canvas agrees with the panel; no new state anywhere
`BandControls` already prints "tracking <x> Hz" from the same atomic (TP-E24:699-707;
sibling card t_5b56d0cb AC-PT9 gates that readout to AsymBell only — the canvas rule
in TP-2 is identically gated). After this design, panel text and canvas position are
the same number, from the same atomic, at the same tick. No new atomics, no new
parameters, no new APVTS values, no new strings.

## 5. Interface contract for the backend card

1. `EQDisplay::displayCenter(int, const eqx::BandParams&) const` — new private helper
   (TP-2 rule, TP-E5:482 mirror). Reuse `BandControls::isSpectralBellType` for the
   type gate.
2. Composite-curve gather (TP-E18 block): AsymBell rows get `bp.freq ← displayCenter`
   on the local copy only; engagement per TP-4.
3. Paint/hit sites per TP-8 table.
4. Ghost/tether paint in the node loop, before the node dot, with the TP-5 condition
   and style; no hit-test entries for them.
5. `bandEditingRange` (TP-E17) already tracks `trackedUi` — leave untouched.
6. No changes to `SpectralEngine.h`, `PitchTracker.h`, the publish loop, or any audio
   path. If any of those seem necessary, the design is wrong — escalate back here.

## 6. Acceptance bar

See `03-acceptance.md` (AC-TP1..AC-TP8). Headline: on the parent's exact 5-note ride
(A1 110 → E2 164.8 → A2 220 → C3 130.81 → G2 98, 1.2 s/note) the node and curve peak
arrive at each note's frequency within 0.5 s of note onset and hold within ±3 Hz
through the steady window; during a gate-closed window the GUI claims ≤0.3 dB where
the audio applies ≈0 dB (today it claims +6.48); with `track = 0` every pixel and
every curve sample is identical to pre-change.

## 7. Sign-off status

Rulings TP-1..TP-9 are ux-designer decisions, decision-complete as written. Owner
review is requested at card completion (ghost-marker style and the TP-6 drag model
are the two taste-judgments; both have rejected-alternative records above).
Implementation routing: follow-up `backend-engineer` card, parent-gated on this card's
sign-off; card id recorded in `00-index.md` and the card completion handoff.

---

## 8. RATIFICATION — AC-TP1 curve contract + engine hook contract (UX1-D1, card `t_b0ffe0cd`, 2026-11-21)

Appended after cluster1 (`t_971354dc`) died on 6 runs without net progress. This
section is binding on the replacement card `t_51195113`: implement exactly what is
ratified here — no new engine surface. Rulings TP-1..TP-9 stand unchanged. One clause
of AC-TP1 (the curve sub-clause) is corrected here; the corrected text is in
`03-acceptance.md`. This card changes no `src/` file; the one `tests/` edit (probe
correction, RT-4) is explicitly authorized by the card body. Line citations in this
§8 are against the live tree at `7ae65e2`+ — §1–§7 grounding remains pinned at
`f80fa4f` and is untouched.

### RT-1 — Grounding: the retired curve clause is unsatisfiable by any faithful render

With the kernel parked at the five melody centers at the scenario's Q≈1 dial value,
the engine taps' OWN response peaks are (engine accessor sweep,
`review/evidence/_calib_tp1_now.txt`):

| note center | engine taps peak | peak Δ from center | peak dB (gain=+6) |
|---|---|---|---|
| 110.00 | 123.68 Hz | +12.4 % | +6.62 |
| 164.81 | 129.95 Hz | −21.1 % | +7.36 |
| 220.00 | 132.11 Hz | −39.9 % | +8.10 |
| 130.81 | 126.78 Hz | −3.1 % | +6.10 |
| 98.00 | 121.66 Hz | +24.3 % | +6.57 |

This is reproduced bit-identical by an independent out-of-repo transcription of the
shipped `eqx::buildBandSpectrum` / `kernelTapsFromSpectrum` /
`evalBandResponseDbTaps` — peaks 123.68/129.95/132.11/126.78/121.66 Hz at
+6.62/+7.36/+8.10/+6.10/+6.57 dB — i.e. it is kernel construction physics, not a
rendering bug. It is also documented engine behavior: the qWindow policy
(SpectralEngine.h:185-229) guarantees peak-within-±10 % only for Q inside the window
and declares the sub-150 Hz "110 Hz wall … honest floor is the sigma=6 clamp". Even
at the delivered window bounds ±3 Hz is unreachable at these centers (110 Hz:
+13.4 % at qWindowHi; 164.81: −6.2 %; 220: −3.1 %; 98: +23 %).

Meanwhile the shipped v4 paint is already curve-faithful: painted `ys[]` ≡ engine
taps at all 5 notes — same peak Hz, same peak dB, whole-row maxdiff 0.0000 dB
(`_calib_tp1_now.txt`, confirmed independently in
`review/evidence/_run_display-truth_d1.txt`). The battery's 9 TP1 curve failures were
produced by the CHECK: the retired clause scanned ±24 px around the node x and
required the curve peak at the note frequency — a bell-peak-at-center premise that
is false for the engine it accepts. No faithful paint could pass it; the 6 attempts
kept expanding engine surface chasing an impossible bar.

**RT-1 ruling:** the AC-TP1 curve sub-clause is corrected (RT-4). The M1C-UI scenario
and node sub-clauses are unchanged.

### RT-2 — Engine hook verdicts (kill 3, ratify 1 replacement mechanism)

Ratified boundary (restates §5 / TP-E15): engine publishes; UI reads published state.
No UI-thread call may mutate engine state; no UI-thread read of a non-atomic engine
member.

1. **`BandBank::getSpectral().updateBandsForUi()` — KILL** (SpectralEngine.h:467;
   called from EQDisplay.cpp:448). It runs `updateBands()` on the UI thread: it
   mutates audio-thread-owned state (`trackers_`, `dirty_`, `spec_`, reassigns the
   `taps_` vectors at :516, `kernelF0_`) concurrently with `process()` → data race on
   the very vectors the paint is reading. "Idempotent when clean" ≠ thread-safe. The
   staleness it was invented to hide (one-hop retune lag at sample time) is properly
   solved by the published slot in RT-3, whose `kernelF0Hz` metadata lets UI and
   probes pin a painted frame to the kernel that produced it.
2. **`SpectralEngine::tapsSnapshot(int)` — KILL as pull-and-copy** (SpectralEngine.h:474;
   EQDisplay.cpp:506). Per paint tick it copies a 1024-`complex` vector out of a
   vector the audio thread reassigns (same race class) — this is the AC-TP7
   regression (2.6 ms → 4.6 ms median). The legitimate need it served (paint draws
   the engine taps, exactly) survives as the published slot below: data crosses once
   per RETUNE, never per paint tick.
3. **`SpectralEngine::kernelFreqHz(int)` — KILL as live getter** (SpectralEngine.h:418;
   EQDisplay.cpp:475). Unsynchronized read of `kernelF0_` (plain double written by
   the audio thread) from UI/probe threads, and it created a second row-anchor source
   of truth next to `displayCenter`'s atomics. Its role moves into the slot metadata.

**RT-2 replacement (the only new engine surface ratified):** a per-band published
tap-snapshot slot, written only by the audio thread, triple-buffered:

```
struct UiTapsSlot { std::vector<std::complex<double>> taps;
                    double kernelF0Hz, kernelQ, kernelAsym, kernelGainDb;
                    unsigned seq; }         // seq published with release semantics
```

After every rebuild inside `updateBands()` (`taps_[b]` reassignment at
SpectralEngine.h:516, and any `dirty_`-triggered rebuild) the engine writes
`slot[(seq+1) % 3]` then `seq.store(seq+1, release)`. UI reads: `seq` with acquire,
then the slot it names, held for the duration of the paint; a paint may lag the
engine by at most one retune — within AC-TP4's existing one-hop ≤0.3 Hz tolerance
and far below the ~20 ms retune cadence vs ~3 ms paint read. No copy on the paint
path; no engine call on the paint path.

### RT-3 — UI curve-paint contract (AC-TP1 green without regressing AC-TP7)

1. The painted composite curve is a rendering of the published-slot taps — that is
   its ONLY authoritative source (RT-1: engine taps ARE the truth the AC-TP1 parity
   now measures).
2. Per-pixel response value = `eqx::evalBandResponseDbTaps(slot.taps, f(x), fs,
   engagement)` — the same shared evaluator the DSP accessor itself runs
   (SpectralEngine.h:424 → :516 pipeline). FORBIDDEN on the paint path: UI-side
   kernel construction or re-centering (`buildBandSpectrum`,
   `kernelTapsFromSpectrum`), per-pixel `bandResponseDb` accessor calls, any
   `std::vector` copy of taps, `std::function` indirection in the per-pixel loop,
   and any SpectralEngine call from the UI thread (kills the 3 hooks of RT-2).
3. Node x remains `displayCenter` (TP-1/TP-2 unchanged; displayed Hz text unchanged).
   The ROW is pinned to the slot: `row.bp.freq = slot.kernelF0Hz` — row-to-taps
   identity by construction, no engine getter needed.
4. Budget: the ratified loop pattern is measured at 2.118 ms median for the full
   861-px composite row (calib probe bench, `_calib_tp1_now.txt:61`); the optimized
   memo path measured 2.6 ms whole-component on the same harness at `95d4caf`. A
   zero-copy direct-call paint lands ≤4 ms median / ≤12 ms p95 (AC-TP7).
5. Engagement values cross as the existing synced atomics (TP-E15) — unchanged.

### RT-4 — AC-TP1 curve clause re-anchored (probe correction applied)

`03-acceptance.md` AC-TP1 amended (labeled): node sub-clauses unchanged (±3 Hz,
≤500 ms onset, ≥600 ms steady — already green: errors 0.01–0.04 Hz). The curve
sub-clause becomes, per note, measured at the paint's own sample instant against the
engine's accessor at that same instant:

- (a) whole-row parity: max over all painted x of |probeYToDb(ys[x]) −
  engine `bandResponseDb(0, f(x), eng)`| ≤ 0.05 dB;
- (b) peak position: painted argmax within 2 px of the engine argmax on the same
  861-point log grid (2 px = 0.815 % ≈ 0.9–1.8 Hz at these centers — quantization only);
- (c) peak magnitude: painted peak dB within ±0.05 of the engine peak dB.

Staleness/pinning detection is preserved by (a): a stale kernel diverges ≫0.05 dB
(kernel parked at the previous note peaks 123.68 vs 129.95 Hz etc.). The gain×engagement
intent is preserved engine-side and already pinned by AC-TP4. "The bell peak sits at
the note" is recorded as a documented engine exception-zone property (RT-1), honestly
rendered at low-Q sub-150 Hz centers — not a display defect.

Probe correction implemented in `tests/display_truth_probe.cpp` (2 old curve checks →
3 engine-anchored checks per note; TP1 block 15 → 20 checks; battery total 95 → 100).
The calibration probe `tp1_calib_probe.cpp` (7ae65e2) is confirmed consistent with
design intent (it measures engine truth, painted parity, staleness, and a perf bench
— all sound) and is NOT changed. Evidence after correction:
`review/evidence/_run_display-truth_d1.txt` (Release harness, 2026-11-21): **TP1 20/20
green with the existing v4 paint** — proving the failures were the check, not the
paint. (That run compiled cluster2's uncommitted ring WIP from the shared tree; its
remaining 7 reds are 5 ghost/drag checks owned by cluster2/cluster3 and 2 TP7 perf
medians — cluster1b scope, RT-5.)

### RT-5 — Cluster1b acceptance bar (`t_51195113`)

Green battery requires: TP1 20/20 (RT-4 checks), AC-TP7 ≤4 ms median / ≤12 ms p95
(re-measured on the Release harness — the 4.6 ms figure at battery16 and 5.4–5.5 ms
at RT-4's run are the copy/indirection cost RT-2/RT-3 removes), `updateBandsForUi`,
`tapsSnapshot`, `kernelFreqHz` deleted from `src/` in the same commit, replaced by the
RT-2 slot. Ghost/tether/drag checks (TP2/TP5/TP6 reds) are cluster2
(`t_dad90646`) / cluster3 scope — cluster1b must not touch their code.

### RT-6 — Ghost/tether and drag clusters: unchanged (confirmation)

No ruling here modifies TP-5/TP-6 (+TP-9 canvas parity, `t_43435339` review-approved
2026-11-20), the DISABLE+VEIL combo matrix (`t_5b56d0cb`, TC-1..8), CANVAS-WRITE
PARITY (`t_87f150c6`), or the KEEP title-strip Hz readout (`t_548358cb`). The battery's
remaining ghost/tether (4) and drag (1) reds are implementation gaps in the running
clusters, not design changes — this card changed no geometry, no visibility rule, no
drag semantics.
