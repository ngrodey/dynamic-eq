# L1 — Verdict & Implications

## Bottom line

The **DSP engine works**: biquad variants, dynamic gating, spectral morphing bell with pitch tracking
and gate all verified green live in this review (Debug build exit 0; eqx-tests, eqx-analyzer-tests,
eqx-processor-tests, eqx-spectral-probe all PASS — probe reproduces 768 latency, +6.01 dB bell,
220.3 Hz tracked pitch, gate 0.00). The HANDOFF/README claims hold.

The **product does not yet work end-to-end** for three structural reasons:

1. **Correctness (P-1, HIGH):** Deleting/disabling a *Spectral Bell* band in the UI leaves the bell
   applied at full engagement and keeps the whole bus on the 768-sample-delay spectral path. A user
   who removes a band hears it still acting. Confirmed live by spike probe (`review/03-dossiers/evidence.md` §4):
   disabled band still shows +6.23 dB gain @ 200 Hz and `anyActive=1`. There is also a fix trap:
   calling `setBandParams` *after* the direct mutation silently no-ops (params-equality early return).
2. **Delivery (P-7/P-8):** No git repo (fix chain has no isolation/rollback) and the installed VST3
   (2026-10-15 06:39) predates the palette change and every fix on this board — the user's DAW
   instance cannot see any fix until a Release rebuild + reinstall runs (V2).
3. **Verifiability (P-10/P-11):** The three open UI issues live in the editor, but there is no GUI
   automation and no Standalone target — today they can only be "verified" by hand in Ableton, which
   is also the standing-policy host the agent cannot drive (no Reaper; Ableton checks deferred to user).

## Implications

- **Ordering matters:** git baseline first (B1) so every subsequent fix is diffable and revertable;
  DSP fixes (B2→B3→B4) before UI fixes can be proven (U-cards) before reinstall (V2).
- **Editor.h/.cpp is a hotspot** (all 3 UI issues + 2 open fixes touch it) in a *shared-dir workspace
  with no worktree isolation*: the UI cards are chained by parent dependencies (U1→U2) so no two
  workers edit the same file concurrently; U3 is deliberately scoped to EQDisplay.cpp only.
- **Latency contract needs a decision before B3** (D-b in card-map): report 768 only when the spectral
  engine is actually active; Ableton's delay compensation must still be ON in the user template.
- **Design note (not a defect):** auto-gain trim recomputes only on parameter changes, freezing while
  a dynamic band's engagement swings — consistent with FabFilter Pro-Q semantics; documented, no card.

## SOURCES
- Live run evidence: `review/02-analysis/verified-baseline.md`, `review/03-dossiers/evidence.md`
- Bug mechanism + probe: `review/02-analysis/dsp-correctness.md`
- UI root causes: `review/02-analysis/ui-issues.md`
- Delivery facts: `review/02-analysis/delivery-hygiene.md`
- Card chain + shared decisions: `review/02-analysis/card-map.md`
