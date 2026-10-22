# B2-GATE — fresh Release+Debug builds + full battery at post-fix HEAD (t_562af4b5)
Build/test gate only, 2026-10-22 (verifier). Headless; no Reaper; no edits to src/, tests/, CMakeLists.txt, or the installed VST3 bundle; no fixes applied.

## HEAD + prerequisite
- HEAD: d53730d1b7dfca378fd0e97cd006462a1cfa7c61 = B1c evidence commit on 416da9b9 = B1b fix 2722ac70bdc2f4a2cf27c11869b913dba58f278d + evidence-only commit (code identical to fix).
- Prerequisite docs/b1c-verify.md: present, VERDICT PASS (read before building).
- B3 (t_6cc756a8) archived with NO landed commit (git log -30 has no b3/smoothing entry; 765d69c..2722ac7 chain is B1b-era only) -> HEAD contains B1b but no B3 commit. Flagged for orchestrator/B4; not a gate blocker (all board parents satisfied; gate verifies HEAD as pinned).

## Builds (fresh throwaway trees; generator 'Visual Studio 17 2022', CMake 4.4.4)
- Release: cmake -S . -B build-gate-b2r; cmake --build build-gate-b2r --config Release -> configure exit 0, build exit 0. Logs build-gate-b2r_cfg.log / build-gate-b2r_build.log (0 error/fatal lines).
- Debug: cmake -S . -B build-gate-b2d; cmake --build build-gate-b2d --config Debug -> configure exit 0, build exit 0. Logs build-gate-b2d_cfg.log / build-gate-b2d_build.log (0 error/fatal lines).
- Each tree produced 11 headless test exes + equinox-dpeq-plugin.vst3.

## Full battery, both configs (11 suites each)
Runner note: repo runtests.ps1 is legacy 2-line single-suite (build/Debug/eqx-tests); gate ran the established full battery pattern per review/evidence/b3_run_probe.bat + b1f_battery_*.txt (each exe invoked from repo root, argv[1]=repo root). runtests.ps1 not edited.
Suites: eqx-tests, eqx-analyzer-tests, eqx-processor-tests, eqx-gui-tests, eqx-spectral-probe, eqx-u2/u2b/u3/u3b/u4/u5-probe.
- Release: 11/11 exit 0; 0 FAIL lines; 483 'ok' check lines; gui OVERALL: PASS (0 failed checks across 7 groups); B1FIX group 7/7 PASS.
- Debug: 11/11 exit 0; 0 FAIL lines; 483 'ok' check lines; gui OVERALL: PASS (0 failed checks across 7 groups); B1FIX group 7/7 PASS.
- Logs: review/evidence/_run_b2gate_release.txt (628 lines), review/evidence/_run_b2gate_debug.txt (629 lines).

## Release VST3 binary (built, NOT installed)
Path: C:\Users\ngrod\equinox-dpeq\build-gate-b2r\equinox-dpeq-plugin_artefacts\Release\VST3\equinox-dpeq-plugin.vst3\Contents\x86_64-win\equinox-dpeq-plugin.vst3
Size 6,860,288 bytes; built 2026-10-22 11:52:36 local.
sha256: 2dd807cb5e0dd81c5a88f67c0d78c7b0849a5799967665e3af1bea520073b581
Install is owned by the B2-INSTALL child (t_49ae118c); visual acceptance by t_6590677d (B4). Installed bundle untouched by this gate.

## Side effects
Battery regenerated existing review/evidence/*.png (test-side writes, not edits); working tree remains dirty in pre-existing review/ files only — src/tests/CMakeLists clean.

VERDICT: PASS — both fresh builds exit 0; 22/22 suite runs exit 0; Release binary hashed.
