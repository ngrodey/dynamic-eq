# _land_dyn_snap — patrol snapshot of run #586 worker temp evidence (land card t_24bb7d2c)

Captured 2026-11-23 ~14:35 by orchestrator patrol from C:/Users/ngrod/AppData/Local/Temp/_land_dyn_* (40 files),
so the worker's dyn-regression diagnostics survive the run lease kill (~15:41).

## Patrol verdict on the bisect captures (VERIFIED)

- All `*_bisect_*` captures (prec2, 2a7f623c, 3bd0536, 08ac68b, 95d4caf2, precursor, e6228ea2, 3fbac70, f80prev*) are
  byte-identical: md5 `71315d34d88fbe2ef0d2b5fc315c1afe` — identical to review/evidence/_land_reg_eqx-tests.txt (the
  09:49 HEAD capture). Every bisect output also contains the current FX3 test names.
- `_land_dyn_bisect_f5d0a62.txt` / `_land_dyn_bisect_b1489c6b.txt` record `No such file or directory` for the bisect
  exes; no `build-bisect-*` dirs exist in the repo.
=> The per-snapshot bisect builds never compiled/ran. The captures are re-runs/copies of the HEAD binary.
   NO commit attribution can be drawn from these files.

## Live git facts (patrol, 2026-11-23)

- src/DSP/Dynamics.{h,cpp} last touched at f80fa4f (2026-11-20 07:41): "FX1 applied-gain ramp + FX2
  engagement-weighted trim + FX3 engagement hold; recalibrated AG-drag gates (FX-A chain, DQ1-DQ4)".
  f80fa4f predates the engine-diff baseline 2a7f623 (2026-11-20 13:26); no lane commit touches the engagement/trim path.
- Core dyn test expectations date to b4ce5fe (B1 baseline). Last known green eqx-tests transcripts: 2026-11-08
  (_run_gw6*/_dvq17*). No green eqx-tests transcript exists anywhere after f80fa4f.
- 6 dyn FAIL signature (engagement 0.0268/0.4596/0.8923 vs 0/0.599/1.0; notch/low-cut/high-cut nulls
  -19.97/-18.98/-21.14 dB vs -40) is consistent with FX2 engagement-weighted trim halving trim depth and FX3
  engagement-hold shifting the knee — i.e. stale pre-FX-A test expectations vs intentional FX-A behavior, OR a real
  FX-A regression. Attribution = debugger card scope, NOT the land card.
