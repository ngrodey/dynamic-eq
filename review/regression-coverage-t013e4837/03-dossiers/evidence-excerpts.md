# L3 dossiers — verbatim evidence excerpts
# SOURCES: review/evidence/_run_dvq_debug.txt (Debug battery, primary line cites),
# review/evidence/_run_dvq_release.txt (Release rollup),
# review/evidence/_run_t9d114a02_qdial_probe41_42.txt (probe41/42 log, lines 1-25).

=== Debug battery header ===
=== DVQ debug gate battery @ 2026-11-07T16:27:45-07:00 ===
built-from: dirty main worktree (HEAD + uncommitted M CMakeLists.txt comment-only, M tests/FilterTests.cpp +section20 t_32e041d9 test)

=== Release rollup ===
# DVQ Release gate battery — t_62d03b3b
Built revision: worktree blobs CMakeLists.txt=b0c0e49b99861403efcc328de0b0ef10c528f9d1 tests/FilterTests.cpp=601154668964f8f4e65c5b5d7833499168eb92c2 (dirty worktree: HEAD 45fda42 + t_32e041d9 spectral-curve test section 20; matches parent t_d2da23f9 baseline blobs)
RESULT: 14/14 suites exit 0; 0 FAIL lines; 1103 'ok' check lines; gui OVERALL: PASS (0 failed checks across 9 groups)
--- 18. Sub-bass cut corner / fc clamp (t_97d5a941) ---
ok     P-1 spectral path inactive after disable      (0.0000 dB, want 0.0000)
ok     D2 note-follow tracked pitch                  (220.0 Hz, want 220.0 +/-1%)
ok     D2 sweep note-follow tracked pitch            (293.7 Hz, want 293.7 +/-2%)
ok     B1FIX counterfactual: peak mapped off-canvas pre-clamp
B1FIX analyzer floor paint + range-default coverage (t_3c4111c8): PASS  (7 checks, 0 failed)
ok     AUTO-1 window top = signal peak + proportional headroom (12 dB @ +/-30) got    -8.9069  want    -8.9069 (tol 0.500)
ok     AUTO-8 silence clamps window at -28 dB (-40 + 12)          got   -28.0000  want   -28.0000 (tol 0.500)
AUTO-RANGE window follows signal peak + proportional headroom (WP-4 rev-2/3): PASS  (17 checks, 0 failed)
ACCEPTANCE: PASS (0 cell failures)
  Low  slope 60    +6.0  e=1.0: swing@f0   8.64 dB  mono yes  corner max|Δ| 14.71  info
SHELF-Q PROBE: ALL CRITERIA PASSED
# t_9d114a02 run log — spectral Q window (probe41) + shelf AC2/AC3 ledger (probe42)
Date: 2026-11-05 (Mountain). Workspace: C:\Users\ngrod\equinox-dpeq (dir lane, shared with t_9f12de9c run 349).
HEAD at verification: 425415e (EQX-Q4b: re-arm spectral specDirty_, t_32e041d9).
Toolchain: MSVC cl /std:c++17 /O2 /EHsc, fs 48 kHz, DTFT bandResponseDb (fs-accurate).

## probe41 — §A spectral-Q acceptance (src/DSP/SpectralEngine.h free-function API)
Command: review/q-slope-probe/_vc41.bat  (cl probe41_acceptance.cpp -> probe41.exe > probe41_out.txt)
Result:  RUN_DONE 0; 26 ok / 0 FAIL; "=== RESULT: PASS (0 failed checks) ==="
AC1 gate centres (edge-of-window vs geometric mid, max|Delta| over 20..20000 Hz sweep):
  100 Hz  dLo 5.25 dB dHi 3.48 dB  peaks 134.5/121.6 Hz  [documented t_195e3eed wall band 115..145 Hz]
  1 kHz   dLo 4.22 dB dHi 3.02 dB  peaks 1052.6 (+5.3%) / 993.5 (-0.7%)
  10 kHz  dLo 3.26 dB dHi 3.20 dB  peaks 9934.9 (-0.7%) / 9934.9 (-0.7%)
S1 regressions: 1 kHz Q1 6.0000 dB exact; 110 Hz wall triple 125.31 Hz/6.669/6.514 vs durable
guard 124.5/6.650/6.506 — PASS.
INFO sweep rows: sub-1.0 dB edge deltas at low centres (e.g. ~220 Hz: dLo 0.61 / dHi 0.45 dB) —
response still varies monotonically across the window (no bit-identical dead travel remains;
the defect's signature 0.0000 dB collapse is gone at every probed centre).

## probe42 — §B shelf AC2/AC3 ledger (measured against sibling t_9f12de9c Option B construction, uncommitted at measurement time)
Command: review/q-slope-probe/_vc42.bat (probe42_shelf.cpp -> probe42.exe > probe42_out.txt)
Result:  RUN_DONE 0; 0 FAIL; "=== RESULT: PASS (0 failed checks) ==="
AC2 LowShelf +12 @1k, plateau @125 Hz, every step 6..96 (16 steps): worst err -0.1693 dB (slope 96,
8 sections); slope 60 now 5 sections +11.8388 (was +9.47 under old 1-pole truncation → 2.5 dB loss);
slope 96 now +11.8307 (was 5.92 → 6.1 dB loss). HighShelf gain-side plateau (2k..23k peak + 8 kHz
mirror): all steps PASS within 0.25 dB.
ok    cut Q: -3.01 dB at dial freq at Q=1              (0.0000 dB)
ok    cut Q: Q=1 cascade maximally flat                (0.0000 dB)
ok    cut Q: -3.01 dB corner invariant across Q        (0.0000 dB)
ok    cut Q: dial live (max |dB| Q=1 vs 4)             (12.6904 dB)
ok    cut Q: dial live (max |dB| Q=1 vs 0.5)           (15.7312 dB)
ok    cut Q: peak height ~ 20log10(Q)                  (0.0089 dB)
ok    cut Q: peak grows monotonically 2->4->36         (6.0117 dB)
ok    cut Q: resonance bounded (Q=36 peak)             (31.1257 dB)
--- 18. Sub-bass cut corner / fc clamp (t_97d5a941) ---
ok    sub-bass deep-damp chain poles strictly inside unit circle (1.0000 dB)
ok    spectral partial: energy and Hann measures agree (0.0000 dB)
ok    spectral partial: audio == engine model == GUI < 0.5 dB (0.0000 dB)
ok    spectral partial: gain follows (1-e)*dry + e*wet (0.0074 dB)
ok    spectral partial: no null deeper than 0.5 dB at any centre (0.6092 dB)
ok    spectral partial: no peak above dialled gain     (5.5035 dB)
ok    spectral partial: engagement -> gain monotonic   (1.3109 dB)
ok    spectral partial: swept ripple inside [0, dialled] (was -21.2 dB nulls) (2.3719 dB)
ok    D1 @1031.25 Hz e=0.315 (was -24.70 dB comb null) (2.3687 dB)
ok    spectral partial: asym 0.5/2.0 audio == model == GUI (0.0000 dB)
ok    shelf Q=1 == legacy cascade (<=0.05 dB)          (0.0000 dB)
ok    shelf slope 6: Q sweep inert (legacy 1-pole)     (0.0000 dB)
ok    shelf Q live: Low 12dB/oct Q1->Q12 >=3 dB        (21.9740 dB)
ok    shelf Q live: Low 12dB/oct Q1->Q12 >=3 dB        (17.6986 dB)
ok    shelf Q live: High 12dB/oct Q1->Q12 >=3 dB       (21.9740 dB)
ok    shelf Q live: High 12dB/oct Q1->Q12 >=3 dB       (17.6545 dB)
ok    shelf plateau pinned at Q extreme                (-5.9801 dB)
ok    shelf plateau pinned at Q extreme                (-6.0029 dB)
ok    shelf plateau pinned at Q extreme                (-6.0029 dB)
ok    shelf plateau pinned at Q extreme                (-5.9891 dB)
ok    shelf plateau pinned at Q extreme                (-6.0016 dB)
ok    shelf plateau pinned at Q extreme                (-6.0016 dB)
ok    shelf dyn e=0 exact passthrough                  (0.0000 dB)
ok    tilt shelf stays Q-inert                         (0.0000 dB)
ok    spectral curve follows param change in one updateAutoGain (0.0000 dB)
ok    auto gain sees spectral band gain programme >=1 dB (1.7417 dB)
ok    net trim follows the dial (was 0.0000 in probe19) (0.4627 dB)
ok    AsymBell trim follows like Bell control          (1.7417 dB)
ok    LowShelf control matches probe19 reference 5.27  (5.2788 dB)
ok    retuned spectral band matches model              (0.0000 dB)
ok    auto gain sees spectral band retune >=1 dB       (4.5695 dB)
ok    dyn spectral band fully engaged on sustained tone (1.0000 dB)
ok    member curve == engine taps at live e            (0.0000 dB)
ok    e=0.5 blend follows gain change (not frozen)     (9.5083 dB)
ok    e=0.5 blend restores original after retune       (0.0000 dB)
ok    trim == -composite integral (dynamic)            (-0.6623 dB)
ok    dynamic spectral band moves auto gain            (2.9681 dB)
ok     P-1 spectral path inactive after disable      (0.0000 dB, want 0.0000)
ok     P-2 latency 0 with spectral path bypassed     (0.0000 dB, want 0.0000)
ok     P-2 latency 0 with symmetric Bell only        (0.0000 dB, want 0.0000)
ok     P-2 latency 768 while spectral path active    (768.0000 dB, want 768.0000)
ok     P-2 latency 0 again after disabling last spectral band (0.0000 dB, want 0.0000)
ok     state tree: freq0                             (200.0000 dB, want 200.0000)
ok     state tree: gain0                             (6.0000 dB, want 6.0000)
ok     state tree: q0                                (4.0000 dB, want 4.0000)
ok     state tree: bellshape0                        (1.0000 dB, want 1.0000)
ok     state tree: asym0                             (1.5000 dB, want 1.5000)
ok     state tree: track0                            (1.0000 dB, want 1.0000)
ok     state tree: gate0                             (1.0000 dB, want 1.0000)
ok     state tree: grange0                           (24.0000 dB, want 24.0000)
ok     state tree: sc0                               (1.0000 dB, want 1.0000)
ok     state tree: en0                               (1.0000 dB, want 1.0000)
ok     round-trip bell re-applied +6 dB @200         (6.1966 dB, want 6.0000)
ok     round-trip auto-track pitch ~200              (200.0 Hz, want ~200)
ok     round-trip spectral path active (latency 768) (768.0000 dB, want 768.0000)
ok     through-processor AsymBell +6 dB @200         (6.2631 dB, want 6.0000)
ok     through-processor AsymBell leaves 10k alone   (-0.0021 dB, want 0.0000)
ok     through-processor spectral latency reported   (768.0000 dB, want 768.0000)
ok     MIDI band pre-note: 440 Hz alone              (0.1719 dB, want 0.0000)
ok     MIDI note-on moves kernel: +6 dB @440         (5.9761 dB, want 6.0000)
ok     MIDI tracked pitch 440                        (440.0 Hz, want 440)
ok     sc=1: SC pitch (440) de-gates band @1000      (0.1534 dB, want 0.0000)
ok     sc=0 control: main tracked -> +6 dB @1000     (6.0079 dB, want 6.0000)
ok     sc=1 tracked pitch follows bus 1 (440)        (440.1 Hz, want ~440)
ok     sc=0 control tracked pitch follows main       (999.7 Hz, want ~1000)
ok     D2 note-follow tracked pitch                  (220.0 Hz, want 220.0 +/-1%)
ok     D2 sweep note-follow tracked pitch            (293.7 Hz, want 293.7 +/-2%)
ok     D2 full 1..24 semitone auto note-follow sweep (24/24 rows)
ok     curve peak sits on boosted note               (pk 218.0 Hz, trk 220.0, pkDb 6.05, eng 1.00)
ok     model curve == measured audio gain            (190.0 Hz: audio +5.87 dB, curve +5.87 dB)
ok     model curve == measured audio gain            (230.0 Hz: audio +6.03 dB, curve +6.03 dB)
ok     model curve == measured audio gain            (120.0 Hz: audio +6.65 dB, curve +6.65 dB)
ok     model curve == measured audio gain            (140.0 Hz: audio +6.53 dB, curve +6.53 dB)
ok     model curve == measured audio gain            (150.0 Hz: audio +6.30 dB, curve +6.30 dB)
ok     static spectral band fully engaged            (eng 1.00)
ok     EQDisplay curve == measured audio gain        (105.0 Hz: audio +6.39, EQDisplay +6.39, engine +6.39 dB)

ALL PROCESSOR TESTS PASSED
SUITE_EXIT eqx-processor-tests 0
ok     B1FIX counterfactual: peak mapped off-canvas pre-clamp
B1FIX analyzer floor paint + range-default coverage (t_3c4111c8): PASS  (7 checks, 0 failed)
ok     AUTO-1 window top = signal peak + proportional headroom (12 dB @ +/-30) got    -8.9069  want    -8.9069 (tol 0.500)
ok     AUTO-8 silence clamps window at -28 dB (-40 + 12)          got   -28.0000  want   -28.0000 (tol 0.500)
AUTO-RANGE window follows signal peak + proportional headroom (WP-4 rev-2/3): PASS  (17 checks, 0 failed)
AUTO-RANGE high-frequency coverage (1k/2k/10k): PASS  (21 checks, 0 failed)

OVERALL core acceptance (T-B + U1 core + U2 + U3-1 + U3-2 + B1FIX): PASS  (0 failed core checks)
OVERALL extended T-D arc contract (EQX-ARC-1 known defect -> follow-up card): PASS  (0 failed contract checks)
OVERALL: PASS  (0 failed checks across 9 groups; exit code == failed checks)
SUITE_EXIT eqx-gui-tests 0
ACCEPTANCE: PASS (0 cell failures)
ok     veiled dial count (freq gain q slope thr range atk rel mix asym grange) got     11  want     11
ok     veil mapping: freq->FREQ gain->GAIN q->Q slope->SLOPE, thr/range/atk/rel/mix->DYN, asym/grange->ASYM (all 11 dials veiled)
OVERALL: ALL PASS
SUITE_EXIT eqx-cd-probe 0
  Low  slope 60    +6.0  e=1.0: swing@f0   8.64 dB  mono yes  corner max|Δ| 14.71  info
SHELF-Q PROBE: ALL CRITERIA PASSED
==probe41==
# t_9d114a02 run log — spectral Q window (probe41) + shelf AC2/AC3 ledger (probe42)
Date: 2026-11-05 (Mountain). Workspace: C:\Users\ngrod\equinox-dpeq (dir lane, shared with t_9f12de9c run 349).
HEAD at verification: 425415e (EQX-Q4b: re-arm spectral specDirty_, t_32e041d9).
Toolchain: MSVC cl /std:c++17 /O2 /EHsc, fs 48 kHz, DTFT bandResponseDb (fs-accurate).

## probe41 — §A spectral-Q acceptance (src/DSP/SpectralEngine.h free-function API)
Command: review/q-slope-probe/_vc41.bat  (cl probe41_acceptance.cpp -> probe41.exe > probe41_out.txt)
Result:  RUN_DONE 0; 26 ok / 0 FAIL; "=== RESULT: PASS (0 failed checks) ==="
AC1 gate centres (edge-of-window vs geometric mid, max|Delta| over 20..20000 Hz sweep):
  100 Hz  dLo 5.25 dB dHi 3.48 dB  peaks 134.5/121.6 Hz  [documented t_195e3eed wall band 115..145 Hz]
  1 kHz   dLo 4.22 dB dHi 3.02 dB  peaks 1052.6 (+5.3%) / 993.5 (-0.7%)
  10 kHz  dLo 3.26 dB dHi 3.20 dB  peaks 9934.9 (-0.7%) / 9934.9 (-0.7%)
S1 regressions: 1 kHz Q1 6.0000 dB exact; 110 Hz wall triple 125.31 Hz/6.669/6.514 vs durable
guard 124.5/6.650/6.506 — PASS.
INFO sweep rows: sub-1.0 dB edge deltas at low centres (e.g. ~220 Hz: dLo 0.61 / dHi 0.45 dB) —
response still varies monotonically across the window (no bit-identical dead travel remains;
the defect's signature 0.0000 dB collapse is gone at every probed centre).

## probe42 — §B shelf AC2/AC3 ledger (measured against sibling t_9f12de9c Option B construction, uncommitted at measurement time)
Command: review/q-slope-probe/_vc42.bat (probe42_shelf.cpp -> probe42.exe > probe42_out.txt)
Result:  RUN_DONE 0; 0 FAIL; "=== RESULT: PASS (0 failed checks) ==="
AC2 LowShelf +12 @1k, plateau @125 Hz, every step 6..96 (16 steps): worst err -0.1693 dB (slope 96,
8 sections); slope 60 now 5 sections +11.8388 (was +9.47 under old 1-pole truncation → 2.5 dB loss);
slope 96 now +11.8307 (was 5.92 → 6.1 dB loss). HighShelf gain-side plateau (2k..23k peak + 8 kHz
mirror): all steps PASS within 0.25 dB.
