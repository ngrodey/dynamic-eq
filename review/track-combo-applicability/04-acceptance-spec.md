# 04-acceptance-spec — AC-PT1..AC-PT10 (normative for the implementation card)

Implementation card: created on this run, assignee `backend-engineer`, parent
`t_5b56d0cb` (id listed in that card's handoff / board). Gate = every AC green on a
git worktree forked from post-landing main + full existing battery green with **zero
edits to existing test sources**. Probe convention: new offscreen target
`eqx-track-combo-probe` (`tests/track_combo_veil_probe.cpp`), exit code == number of
failed checks (repo probe convention, TG32/TG33 patterns); synthetic mouse per the
`juce9-synthetic-mouse-events` skill; build/run per `equinox-shared-lane-build-hygiene`.

Decision rulings: TC-1..TC-8 (`01-decision.md`). Copy strings: `02-copy-matrix.md`
(byte-equality is contractual).

## AC-PT1 — Dim+reason state (all 11 non-AsymBell types × static/dynamic)
For each Bell/Shelf/Plate/… variant: three combo veils visible; each veil's bounds
equal its target combo's bounds exactly; combo `isEnabled() == false`; combo tooltip
and helpText byte-identical to the canonical strings; combo… (parity, TC-4) — the
*veil cell* carries tooltip/helpText = canonical and description = short mirror;
veil cell `isAccessible() == true`. Mirror the u4 veil-expectation idioms (TG32/TG33).

## AC-PT2 — AsymBell unchanged (behavior parity)
Type `AsymBell` (static and dynamic): combos enabled, combo veils hidden, tooltips
empty; all three controls function exactly as shipped today; the existing
`eqx-u4-probe` and GUI batteries remain green without modification.

## AC-PT3 — Engagement impossible while dimmed
Synthetic click / drag / wheel on each dimmed combo: APVTS raw values for
`track`/`gate`/`sc` byte-identical before vs after; combo displayed selection
unchanged; no press arming during a held press (AC-H2 press-immunity semantics); no
keyboard/focus engagement path added. (Acceptance bar: "the Track control cannot be
engaged".)

## AC-PT4 — Reason reachable on hover
`mouseEnter` on a dimmed combo veil arms the stock tooltip timer and the shown tip
equals the canonical string exactly; hover hairline visible (`isHoverOutline`), mouse
exit clears it; veil itself never swallows hover (TG6).

## AC-PT5 — Flip is synchronous for UI, ≤2 timer ticks for host writes
Writing the type via the panel `typeBox` flips enabled+veil-hidden in the same
`onChange` call (typeBox already re-derives groups synchronously, TG9). Writing type
via host APVTS flips within ≤ 100 ms (the 20 Hz veil timer, TG10).

## AC-PT6 — Locked, not reset (value preservation)
Set `track=2` (and `gate=1`, `sc=1`) on a Bell band via APVTS: combo shows "MIDI"
dimmed with veil reason; value remains exactly 2 across veil toggles; swapping the
band to Spectral Bell makes the combos live with the retained selections (TC-5). UI
veil code paths never write parameter values (assert via APVTS change log).

## AC-PT7 — Registry index stability (frozen API)
`veiledDialCount() == 11`; `veiledDialAt/veilCell/veilAt(0..10)` unchanged in build
order (TG5/TG8). New combo-veil accessor surface (e.g. `trackVeilCount()==3`,
`trackVeilAt(0..2)` in track/gate/src order) — dial indices are never renumbered
(AC-U4/CA8 contract; TC-3).

## AC-PT8 — Copy budget + byte-equality
Canonical strings in the binary match `02-copy-matrix.md` exactly (UTF-8), each
≤ 90 chars; short mirrors byte-identical to their table rows; the mandated sentence
"Pitch tracking available on Spectral Bell bands only" occurs verbatim in the Track
string. Re-run the budget script (`tc_build_grounding.py` prints the measurement).

## AC-PT9 — Tracking readout gated (TC-6)
With `track > 0` on any non-AsymBell band, the "tracking …" readout paints NOTHING
(probe seam: expose the readout text decision as a queryable helper returning an
empty String when the group is inactive, or assert on the paint layer). On AsymBell
the readout strings are unchanged. This is the lane's only paint-region edit;
serialize with any t_43435339 implementation touching the same region.

## AC-PT10 — Zero collateral change
`git diff` shows empty `src/DSP/**`; existing 14 test targets all green; existing
test sources byte-unchanged; `CMakeLists.txt` diff adds only the new probe target;
the 27 shipped reason strings untouched; APVTS parameter set/ranges/names untouched.

## Lane gates (repo conventions inherited)
- OS-1 boundary honored (presentation only — no DSP/param semantics);
- G7-style: this lane only *adds* dimming where DSP proves zero-effect — never dims
  a live control, never un-dims one without a capability decision;
- re-gate all evidence targets green after landing before the card completes.

## Hotspot warnings for the implementer
- `BandControls.cpp` / `BandControls.h` are multi-lane hotspots (landed canvas lane;
  open UX-1 lane t_43435339). The dossier pins `TG15` (readout, :699-707) and `TG16`
  (resized loop, :760-770) at `f80fa4f` — **re-anchor line numbers against post-landing
  HEAD before editing** (CA8 rule).
- If the UX-1 implementation card lands first, re-read the readout region and confirm
  AC-PT9 against its new shape before patching.
