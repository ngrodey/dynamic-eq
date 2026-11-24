# DIAG-TP1 verdict — AC-TP1 painted-vs-engine parity defect at b1489c6 (t_68fd1945)

## THE FIX (exactly one instruction for FIX-TP1 t_551c6ca3)

**`src/DSP/SpectralEngine.h` — change the acquire-side slot index from `(s - 1u) % kUiSlotBuffers` to `s % kUiSlotBuffers` at BOTH occurrences, in the same commit:**

- **`SpectralEngine.h:520`** (`uiSlotTapsRef`):
  `return uiSlots_[size_t(b)][(s - 1u) % kUiSlotBuffers].taps;` → `return uiSlots_[size_t(b)][s % kUiSlotBuffers].taps;`
- **`SpectralEngine.h:503`** (`uiSlotAcquire`, identical expression, mirrors the buffer the metadata is read from):
  `const UiTapsSlot& src = uiSlots_[size_t(b)][(s - 1u) % kUiSlotBuffers];` → `const UiTapsSlot& src = uiSlots_[size_t(b)][s % kUiSlotBuffers];`

Do not change `publishUiTaps` (`:485`, `dst = (s + 1) % kUiSlotBuffers`) — the publisher side is correct; only the reader index is off by one publish. Race-safety of the new index: the buffer `s%3` named by seq `s` is written again only by the publish that runs with pre-bump seq `s+2`, i.e. three retunes later — exactly the "writer needs 3 more retunes before it reuses that buffer" invariant already documented at `SpectralEngine.h:513-514`.

## Root cause (chain, each link verified)

1. `publishUiTaps` (SpectralEngine.h:483-494) writes the newest taps into buffer `(s+1)%3` **before** bumping seq to `s+1`.
2. `uiSlotAcquire` (:503) and `uiSlotTapsRef` (:520) read buffer `(s−1)%3`. With `s` = the just-bumped value, the just-written buffer is `s%3` — so the reader names the buffer written by the **second-newest** publish: paint always sees taps/metadata **one retune behind** the engine's live `taps_`, and after the first publish (`s=1`) it names a never-written buffer (empty taps, kernelF0Hz 0).
3. At a measurement mid-note (battery settle 44 blocks = 0.479 s), the engine has already retuned to the new note but the lagged slot anchor is the **previous note's** kernel → `paintRowTapsStale` (gate compares slot.kernelF0Hz vs trackedUi, EQDisplay.cpp:552-556) fires → rebuild path `c.owned = …; c.tapsRef = &c.owned` (EQDisplay.cpp:557-559).
4. `curves.push_back(std::move(c))` (EQDisplay.cpp:563) **moves `c.owned`** while `c.tapsRef` still points into it; the row-eval loop (EQDisplay.cpp:571-577) then calls `evalBandResponseDbTaps` on the moved-from (size-0) vector → **exact 0.0 dB flat row** for that band.
5. Result: painted curve = flat 0.0 vs engine-anchor row → delta = engine-row peak dB, painted peak at scan-edge x=2 (20.33 Hz), peak offset = engine peak x − 2. Battery notes 4-5 are GREEN only because the real YIN retune cadence (decay ×0.92 + snap + >0.4 % lerp wobble ⇒ several publishes per note) happened to put the lagged reader on a fresh row at the measurement instant — zero-copy taps that are still one publish stale ⇒ the battery's tiny residuals 0.0202/0.0483 dB (0.0013/0.0047 peak dB). Green-vs-red is mod-3 alignment luck, not correctness.

## Sim proof (review/evidence/_c1b_diag_tp1_sim.py, python3, ~90 s, no build)

| Variant | notes 1-3 | notes 4-5 |
|---|---|---|
| **V0 = as shipped** (lagged acquire + move-alias) | flat 0.0000 @x=2; maxdiff **6.6245 / 7.3555 / 8.0957** dB; off **219 / 225 / 227** px — battery: 6.6245 / 7.3553 / 8.0953, 219 / 225 / 227 **✓ exact** | flat (needs cadence) |
| **V1 = V0 + battery-implied YIN publish cadence** | same exact reds ✓ | **GREEN**, residuals 0.0228 / 0.0270 dB — battery 0.0202 / 0.0483 ✓ same mechanism & magnitude |
| **V2 = FIX ONLY** (`src = s%3`) | **maxdiff 0.0000 dB, off 0 px, all 5 notes** ✓ | ✓ |
| **V3 = alias fixed only** (lagged acquire kept) | notes 2-5 **maxdiff 1.15-3.98 dB → still RED** → lag alone breaks parity even without the move-alias | red |
| **V4 = both fixed** | 0.0000 dB all notes (reference) | ✓ |

Model peak table reproduces the battery engine-anchor rows to ≤0.0004 dB: k@110 → +6.6245 @x221 (123.68 Hz); k@164.8 → +7.3555 @x227 (129.95 Hz); k@220 → +8.0957 @x229 (132.11 Hz).

## Candidate hypothesis ranking (as tasked)

- **(a) stale/lagged taps in the slot (publish/acquire, seq semantics): CONFIRMED — primary.** V2 greens deterministically; V3 shows lag alone is fatal.
- (b) complex-taps conjugate/scale mismatch: **refuted** — replica `evalBandResponseDbTaps` matches engine peaks within 0.0004 dB.
- (c) row-center vs displayCenter / xToFreq mapping: **refuted** — replica `20·1200^(x/860)` reproduces battery peak x-positions exactly.
- (d) `kernelF0Hz` vs killed `kernelFreqHz` semantics: **refuted as independent cause** — same value fed the gate (EQDisplay.cpp:549 comment); the difference is purely the lag introduced by (a).

## Ordering note — dead hooks (task question 4)

`kernelFreqHz` (SpectralEngine.h:413 comment block), `updateBandsForUi` (:454), `tapsSnapshot` (:459) are **already physically removed in b1489c6** — a full `grep -rn` across `src/` and `tests/` finds **zero live declarations and zero call sites**; every remaining occurrence is an explanatory comment (SpectralEngine.h:413/454/459, EQDisplay.cpp:305/466/496/542/549/781/803, EQDisplay.h:83, and probe comments in tests/). All live paint call sites already switched to the slot (`uiSlotAcquire`/`uiSlotTapsRef` at EQDisplay.cpp:552-555) in b1489c6. **Therefore hook removal does not interact with parity; no src call site needs switching in the fix commit** — FIX-TP1 touches only the two acquire index expressions. Preserve TP2/TP6/TP7: they paint through the same zero-copy path; the fix makes those reads fresher, never different-in-kind, and keeps the 3-buffer race-free invariant.

## Latent co-bug (finding, NOT the named fix)

The `std::move` alias at **EQDisplay.cpp:563** is confirmed as the mechanism producing the battery's *exact* 0.0000 dB rows (V0-without-alias, V3, shows different reds). After the acquire fix the staleness gate stops misfiring mid-note, so the rebuild/alias path is not reached in TP1's scenarios (V2 = all green with the alias still present). It remains latent for genuine staleness windows (first paint, drag transitions with mid-crawl anchors). FIX-TP1 may additionally change `curves.push_back(std::move(c))` to a copy (or re-point `c.tapsRef` after the push) as a same-commit hardening, but the single named fix for AC-TP1 is the acquire index change above.

Reproduce: `cd 'H:/AI Projects/equinox-dpeq' && python3 review/evidence/_c1b_diag_tp1_sim.py`
