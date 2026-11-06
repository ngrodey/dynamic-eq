# Canvas-drag veil parity — grounding dossier (S1 .. S12)

**Re-verification method (2026-11-05, this card's run, HEAD 5d535f6):** every quoted line
below was extracted programmatically from its pinned source by `cdv_build_grounding.py`
(no hand transcription) and re-asserted at build time. `src/Plugin/EQDisplay.cpp`,
`src/DSP/Biquad.h`, `src/DSP/BandBank.h`, `tests/u3b_gesture_probe.cpp` are byte-identical
HEAD<->worktree (`git diff --name-only HEAD` over the checked paths returned only the lane's
tests/FilterTests.cpp + tests/u4_context_groups_probe.cpp). BandControls.{h,cpp} are under
active editing by lane t_73048665 (CA8 hotspot) and their quotes are pinned via
`git show HEAD:<file>`; live drift was observed mid-run in this card's reads (mask
derivation at HEAD :264-266 appeared at worktree :292-294; the reason-matrix region churned
between reads) — direct confirmation of the lane-serialization requirement (CA8/AC-U4).
`grep -c "typeUses" src/Plugin/EQDisplay.cpp` = 0 and the empty EQDisplay diff confirm the
zero-gating claim live.

**Shipped-state note:** `reasonForVeiledDial` is NOT in HEAD (`git show HEAD:src/Plugin/BandControls.cpp | grep -c reasonForVeiledDial` = 0) — the 27-string reason matrix is the
lane's own CA4 deliverable (S7). Copy decisions therefore anchor to the committed normative
inventory (01-record / 03-grounding / 02-copy-matrix), not to a live function body; the
follow-on must bind canvas tooltips to the lane's landed matrix verbatim.

---


### S1 — Node drag writes freq+gain with zero type gating
File: src/Plugin/EQDisplay.cpp
141    void EQDisplay::updateBandFromDrag(int band, const Point<float>& pos) {
142        const double f = std::clamp(xToFreq(pos.x), 20.0, 24000.0);
143        const double g = std::clamp(yToDb(pos.y), -36.0, 36.0);
144        setRawParam(EquinoxProcessor::bandParamId(band, "freq"), f);
145        setRawParam(EquinoxProcessor::bandParamId(band, "gain"), g);
146    }

### S2 — Placement (double-click) writes en+freq+gain, ungated
File: src/Plugin/EQDisplay.cpp
654                    setRawParam(EquinoxProcessor::bandParamId(i, "en"), 1.0);
655                    setRawParam(EquinoxProcessor::bandParamId(i, "freq"), xToFreq(pos.x));
656                    setRawParam(EquinoxProcessor::bandParamId(i, "gain"),
657                                std::clamp(yToDb(pos.y), -36.0, 36.0));

### S3 — Gesture bracket arms freq AND gain for any node drag, regardless of group
File: src/Plugin/EQDisplay.cpp
787        switch (mode) {
788            case DragMode::node:      grab("freq"); grab("gain"); break;
789            case DragMode::q:         grab("q"); break;
790            case DragMode::threshold: grab("thr"); break;

### S4 — Q-ring hit test applies to every enabled band, no type check
File: src/Plugin/EQDisplay.cpp
148    int EQDisplay::hitTestQRing(const Point<float>& pos) const {
149        for (int i = 0; i < eqx::kMaxBands; ++i) {
150            const auto bp = displayBandParams(processor, i);
151            if (!bp.enabled) continue;

### S5 — The shipped single source of truth (published for graph gating)
File: src/Plugin/BandControls.h (git HEAD)
157        // Single source of truth for the rules — public so U3b/U5/U6 lanes gate
158        // graph affordances on the same applicability instead of re-deriving it:
166        static bool typeUsesFreq(int typeValue) noexcept
167            { return typeValue != 7 && typeValue != 8; } // except TiltShelf/FlatTilt
168        static bool typeUsesGain(int typeValue) noexcept
169            { return typeValue == 0 || typeValue == 2 || typeValue == 3   // Bell, LowShelf, HighShelf
170                    || typeValue == 8 || typeValue == 10; }               // FlatTilt, AsymBell
171        static bool typeUsesQ(int typeValue, double slopeDbOct) noexcept
178                default: return false;                                    // TiltShelf/FlatTilt: no Q dimension (addTiltSections ignores fMid; FlatTilt has no frequency)

### S6 — Panel mask derivation (type-only for freq/gain -> mode-blind veil)
File: src/Plugin/BandControls.cpp (git HEAD)
264        if (typeUsesFreq(type))                        active |= kGroupFreq;
265        if (typeUsesGain(type))                        active |= kGroupGain;
266        if (typeUsesQ(type, slope))                    active |= kGroupQ;

### S7 — The canonical veil-reason matrix is the lane's frozen CA4 deliverable
File: review/control-applicability/01-record.md
77    2. **Reason copy source:** static pure `reasonForVeiledDial(group, type, dyn,
78       slopeDbOct)` emitting the 27-string canonical matrix verbatim

### S7b — Frozen 27-string inventory rows for the tilt cells (group character counts)
File: review/control-applicability/03-grounding.md
27    Frequency group (2 rows): Tilt Shelf (62), Flat Tilt (50).
28    Gain group (6 rows): Notch (51), Band Pass (51), All Pass (45), Low Cut (41),
29    High Cut (42), Tilt Shelf (39).

### S8 — Ratified short-reason copy for the same cells
File: review/dim-reason-cue/02-copy-matrix.md
29    | Tilt Shelf, any slope | 'Q: N/A — Tilt Shelf has no Q dimension; the tilt is shaped by Slope' |
30    | Flat Tilt, any slope | 'Q: N/A — Flat Tilt has no Q dimension; it is a fixed-gain tilt' |
50    | Tilt Shelf | 'Frequency: N/A — the Tilt Shelf tilt axis spans the whole band' |
51    | Flat Tilt | 'Frequency: N/A — Flat Tilt has no centre frequency' |
62    | Tilt Shelf | 'Gain: N/A — Tilt amount is set by Slope' |

### S9 — U4 corpus masks prove tilt freq is veiled in BOTH modes (CD-9 anchor)
File: review/title-strip-hz/02-signoff.md
60    | Candidate-affected rows | **4 of 30**: idx 22 `tiltshelf_static` (`SLOPE`), 23 `tiltshelf_dynamic` (`SLOPE\|DYN`), 24 `flattilt_static` (`GAIN`), 25 `flattilt_dynamic` (`GAIN\|DYN`) — masks corroborate the §RC2 asymmetry live | probe table read this run |

### S10 — Tilt Shelf DSP consumes neither freq nor gain
File: src/DSP/Biquad.h
392    inline void addTiltSections(std::vector<BiquadCoeffs>& out, double /*fMid*/, double fs,
393                                double slopeDbOct, int nSections = 8) {
404        addTiltSections(out, 0.0, fs, slope, 8);

### S11 — Dynamic-mode detector DOES consume freq (tilt types) and hardcodes Q=0.7
File: src/DSP/BandBank.h
525        BiquadCoeffs detectorFilter() const {
526            const double f = std::clamp(params.freq, 10.0, fs_ * 0.499);
533                case BandType::TiltShelf:
534                case BandType::FlatTilt: return design::bandPass(f, fs_, 0.7);

### S12 — u3b B1 (exactly-one-bracket node-drag test) drags a Bell band -> survives the gate
File: tests/u3b_gesture_probe.cpp
168        setRaw(apvts, "freq0", 1000.0);
179        // ---------- B1: node drag -> EXACTLY one begin/end pair on freq0 AND gain0,
208            check("B1 freq0 begins == 1",  cFreq.begins, 1.0, 0.001);
214            check("B1 freq0 lands at target", raw(apvts, "freq0"), xToFreq(600.0), 3.0);

(probe context: u3b setup lines 167-174 carry no `type0` write — band 0 stays type 0 Bell,
freq+gain both active under the S5 masks, so B1's exactly-one-bracket assertions survive
unchanged. Tilt band types appear in zero tests/*.cpp files
(`grep -ln "flattilt|tiltshelf|TiltShelf|FlatTilt" tests/*.cpp` = 0 files, verified this run)
— the gate breaks no existing probe assertion.)
