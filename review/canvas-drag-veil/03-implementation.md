# Canvas-write parity — implementation record (append-only, L2)

Card **t_8af305da** (backend-engineer) · 2026-11-06 · parents **t_73048665** (lane, landed `1642c80`) + **t_87f150c6** (decision `62269bf`) both verified green before start; re-anchoring of every `02-grounding.md` line number against post-landing HEAD performed this-run (CA8 drift rule honored: all excerpts below are live-HEAD anchors, not the decision-day anchors).

## Surface implemented (file:hunk → ruling)

All gating lives in `src/Plugin/EQDisplay.cpp` (+164/−11) and `src/Plugin/EQDisplay.h` (+65). EQDisplay contains **zero type-rule literals** — every gate is a call into the shipped `BandControls::typeUsesFreq/Gain/Q` predicates (CD-1/CD-6).

| Hunk | Line (live HEAD-worktree) | Ruling |
|---|---|---|
| `BandControls.h` include | :3 | CA4 binding — matrix consumed as landed by t_73048665 |
| `updateBandFromDrag` axis gates | :155/:158 | CD-1/CD-2/CD-6: freq/gain written only where mask consumes; gated writes **skipped** (param untouched — no clamp, no write-restore) |
| `hitTestQRing` Q gate | :172 | CD-6 Q row: `!typeUsesQ(type, slope)` → ring un-hittable; **ring visual untouched** (CD-4) |
| `nodeHoverReason()` | :654-665 | CD-5: fully-locked node (Tilt Shelf, CD-7) gets tooltip = `BandControls::reasonForVeiledDial(kGroupFreq, type, dynamic, slope)` verbatim — the landed 27-string matrix cell, zero new strings (CA5). Half-locked nodes return `{}` (mirrors veil AC-H2: live/armed cells never show a reason) |
| `getTooltip()` / `mouseMove` / `mouseExit` | :667-679 | stock `SettableTooltipClient` path (AC-H1 precedent); AC-H3 mirror: hover identity dies on exit |
| `armGestureFlash` / `pumpGestureFlash` | :681-693 | CD-5 drag-attempt cue = ratified wordless event-flash layer, `kFlashTicks=30` envelope + re-arm-replaces semantics copied from the q-slope-coupling-cue lane (CC-V2) |
| `mouseDown` locked-node bookkeeping | :704-716 | `lockedGestureBand` remembers a fully-locked node so mouseUp can tell a drag attempt (flash) from a select-only click (no cue; select stays live, CD-7) |
| placement rule in `mouseDown` | :753-772 | CD-8: double-click **freq write UNGATED for every type** (CA9 SO-2 Hz-as-identity); placement **gain write mask-gated** (`typeUsesGain`), existing value preserved on gated types (skip-not-clamp) |
| `mouseDrag` drag sample flag | :787 | `gestureDragged` — flash arms only on a real drag attempt against a locked node |
| `beginGestureBracket` mode/mask arming | :929-934 | CD-2: `grab("freq")`/`grab("gain")` now conditional on the mask — the pinned unconditional `grab("freq"); grab("gain")` defect closed; Q/threshold brackets unchanged (gate already upstream) |
| dynamic-mode tilt lock | via masks + bracket row selection | CD-9: `typeUsesFreq` returns false for tilt types in **both** modes (U4 masks idx 22-25 carry no FREQ, S9) — no canvas-side exception exists in the code |

## Acceptance evidence (AC-CD1..AC-CD8)

New suite `tests/canvas_write_parity_probe.cpp` (target **`eqx-cd-probe`**, `/utf-8`, MouseRig virtual-time rig mirroring the u3b SyntheticPeer convention). Double run byte-identical (sha256 `27845583fd9c…`, 69 checks / 0 failures, `OVERALL: ALL PASS`): `review/evidence/_run_eqx-cd-probe_run1.txt`, `_run_eqx-cd-probe_run2.txt`.

- **AC-CD1** — CD-A (Tilt Shelf static) + CD-B (Tilt Shelf dynamic): node drag both axes → freq AND gain params unchanged, **zero** APVTS begin/end AND zero valueChanged events (`GestureCounts` listener). CD-B additionally asserts the flash cue arms in dynamic mode too.
- **AC-CD2** — CD-D (Flat Tilt): horizontal drag leaves freq unchanged (`brackets == 0`, value exact 1000 Hz); vertical drag moves gain (`brackets == 4` over two gestures); CD-E (Notch + AllPass): gain axis never armed (`gain brackets == 0`, value byte-exact) while freq stays live.
- **AC-CD3** — CD-G: double-click placement on tilt types lands freq at click position (ungated); gated placement **gain** keeps the APVTS type default (skip-not-clamp proven: 6.0 preserved, not click-Y 0.0).
- **AC-CD4** — every locked-gesture row asserts `valueChanged == 0` on the locked param (APVTS undo coalesces on begin/change/end; zero events ⇒ no undo item).
- **AC-CD5 (panel quiescence / AC-U4)** — full 11-suite battery re-run fresh this-run: `eqx-tests, analyzer, processor, shelf-q, u2, u2b, u3, u3b, u5, spectral, u4` — **all exit 0 and stdout byte-identical to the committed goldens**, including the 30-state U4 corpus. CD-H additionally proves canvas paint quiescence: idle render byte-identical to baseline (PNG-encode memcmp), armed/tail flash outline is *additive* only (≥50/≥30 differing sample rays), select-only click arms no flash.
- **AC-CD6** — `eqx-u3b-probe` stdout byte-identical to golden (B1 Bell drag survives untouched, S12); `eqx-u3-probe` byte-identical; threshold-mode checks unaffected.
- **AC-CD7** — this probe **is** the new canvas gesture probe; rows CD-A/CD-B (tilt static+dynamic locked axes), CD-D (Flat Tilt live gain axis) present; evidence per `review/evidence/_run_<suite>.txt` convention.
- **AC-CD8** — tooltip strings are shipped matrix cells compared **at runtime** against `BandControls::reasonForVeiledDial` output (CD-A: hover string == shipped FREQ/TiltShelf cell; copy anchors via `veilReasonForParam` against `frozenCopy`-decoded `CharPointer_UTF8` constants). `git diff HEAD` on the EQDisplay hunks contains **zero new user-facing string literals** (CA5 31-string freeze intact); the only added quotes are `#include "BandControls.h"` and comment prose.

## Control-applicability boundary audit (CD-3/OS-1/OS-2/CA3)

- Diff touches **no** `BandControls.*`, `Dial.*`, veil fill, `setEnabled`/`setRange`/timer lines: panel static layer untouched; EQDisplay calls the predicates read-only.
- Node paint untouched: drill below proves the u3b canvas captures render byte-identical with my hunks **absent vs present**.

## Probe-side calibration incidents (all in `tests/` only; no shipping-code impact)

1. **UTF-8 carrier**: probe reason literals compiled as per-byte mojibake (`c3 a2…`) vs landed clean em-dash (`e2 80 94`); fixed by adopting the lane's landed idiom `frozenCopyProbe = String(CharPointer_UTF8(literal))`, then re-anchored CD-A comparisons against the shipped matrix call itself (zero-trust local literals). `String::length()` counts UTF-8 units (56-char row reads 62).
2. **MouseRig multi-click**: separate gestures landing inside JUCE's 300 ms multi-click window arrived as click #2 (double-click path); fixed with virtual-time `rest()` (400 ms) between gestures; `dbl()` keeps its two downs inside the window then rests.
3. **Geometry anchors**: one CD-E target was hand-computed wrong (3000 Hz → x=578 is correct; a mis-memoized 636 sent hitTest off-node); all drag targets re-anchored to the probe's own `freqToX` helpers with ratio expectations `f0·exp(dX·ln(hi/lo)/W)` — helper-anchored, no hand pixels.
4. **Expectation calibrations**: CD-G gated-placement gain expectation 0.0→6.0 (skip preserves default); CD-H floors via `checkBool` (≥50 armed / ≥30 tail differential vs baseline image); CD-D bracket count 2→4 (two gestures × begin/end).

## Environmental note — pre-existing PNG golden drift (NOT this card)

Re-running the battery in `build-gate-t730` rewrites six tracked PNG captures (`u4_s1..s4`, `u6b_r9_nodes_selected/unselected`) with a few-byte diff vs the committed goldens. **Drill proof this-run**: with my EQDisplay hunks stashed away (pure HEAD rendering), `eqx-u3b-probe` reproduces the *same* drifted bytes (`sha256 229553fa…`) as with my hunks applied — the drift is environmental (build-dir/host re-render vs the goldens committed at `d27a46c`), fully pre-dating this card; canvas paint is provably unchanged by this card (CD-4). Recommend the orchestrator re-baseline these six PNGs once, deliberately, in a single lane.

## Hotspot flags (CA8)

- `src/Plugin/EQDisplay.{h,cpp}` joined the BandControls/Dial serialization hotspot this card (hover/cue/gate machinery lives in the same file the veil lane just touched). No sibling card currently edits EQDisplay (comment threads checked); flag stands for future lanes.
- Uncommitted-hunk manifest this card: `src/Plugin/EQDisplay.{h,cpp}`, `tests/canvas_write_parity_probe.cpp` (new), `CMakeLists.txt` (`eqx-cd-probe` target hunk), evidence `_build_t8af305da.log`, `_build_t8af305da_full.log`, `_run_eqx-cd-probe_run1/2.txt`. Foreign uncommitted hunks (`tests/FilterTests.cpp`, the six drifted PNGs, `BandTabStrip` CMake lines) belong to other lanes and were left untouched.
