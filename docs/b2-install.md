# B2-INSTALL — R4 delete-then-copy reinstall + sha256 verify (t_49ae118c)

Reinstall only, 2026-10-22 12:29–12:43 MDT (verifier). Filesystem operations only: no builds, no test
runs, no edits to src/, tests/, CMakeLists.txt, no DAW launched. Successor of archived t_ab34da76 (B2);
bundle built by t_562af4b5 (B2-GATE). Visual/host acceptance of the installed bundle stays on t_6590677d (B4).

## Preconditions (verified before touching anything)
- `docs/b2-gate.md` present (30 lines, VERDICT PASS): Release+Debug configure/build exit 0, 11/11 suites
  exit 0 per config, 0 FAIL lines, gui OVERALL PASS; Release VST3 path + sha256 S recorded (line 22/24).
- S (sha256 recorded by the gate, re-derived from disk by this run): `2dd807cb5e0dd81c5a88f67c0d78c7b0849a5799967665e3af1bea520073b581`
- HEAD check vs the hash pinned in docs/b2-gate.md (line 5): pinned HEAD-under-test `d53730d1b7dfca378fd0e97cd006462a1cfa7c61`;
  live HEAD `b8095b9728e9f94141f071da51237a86cd69f45c`. Live HEAD is the direct child of the pinned hash
  (`git rev-parse HEAD^` == `d53730d1…`) and the gate commit itself — the doc cannot exist without it.
  Delta `d53730d1..b8095b9` is exactly `docs/b2-gate.md`, `review/evidence/_run_b2gate_release.txt`,
  `review/evidence/_run_b2gate_debug.txt`; `git diff --name-only d53730d1..b8095b9 -- src tests CMakeLists.txt`
  is empty -> zero code delta, gate state intact, no post-gate code landed. Non-blocking (interpretation
  recorded rather than blocked on a literal string mismatch that the gate commit makes impossible).
- Working tree: `git status --porcelain -- src tests CMakeLists.txt` empty (only pre-existing `review/`
  evidence dirt left by the parent gate run; untouched by this task).
- Gated bundle source exists at the path recorded in docs/b2-gate.md:
  `C:\Users\ngrod\equinox-dpeq\build-gate-b2r\equinox-dpeq-plugin_artefacts\Release\VST3\equinox-dpeq-plugin.vst3`

## Bundle identity
`HANDOFF.md` lines 18 and 112 pin the install location: `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`.
Prior install evidence: the installed binary carried mtime 2026-10-20 18:17 and sha256 `4cce8df9…` — the V3
delivery-gate reinstall (t_cc341dae). Stale relative to the B2 gated build, as expected for a reinstall task.

## Step 1 — BEFORE snapshot (full listing of the VST3 dir)
Recursive manifest taken with `find -printf 'F|%p|%s|%mtime\n'` + dirs: **134 entries** (89 files, 45 dirs).
Top level: **44 items** (29 .vst3/other files, 15 directories).

```
BEFORE — C:\Program Files\Common Files\VST3  (name | type | bytes | mtime)
Captain Epic                     dir
iZotope                          dir
MAAT                             dir
ROLI Studio Player.vst3          dir
Scaler 3 Audio.vst3              dir
Scaler 3.vst3                    dir
Scaler Detector Audio.vst3       dir
Scaler Detector.vst3             dir
Serum.vst3                       dir
Serum2.vst3                      dir
Slate Digital                    dir
equinox-dpeq-plugin.vst3         dir   <-- target bundle
equinox-spatial-plugin.vst3      dir
spx-probe.vst3.disabled          dir
spx-probe2.vst3.disabled         dir
Addictive Keys.vst3              file   49008640  2025-07-12 18:38:47
Auburn Sounds Panagement 2-64.vst3 file 2714624   2021-07-05 13:22:58
Battery 4.vst3                   file   74679520  2023-01-06 07:33:00
Bite.vst3                        file   38491872  2023-02-27 07:04:45
Choral.vst3                      file   38456032  2023-02-27 07:01:03
Dirt.vst3                        file   38484192  2023-02-27 06:43:22
Driver.vst3                      file   23144672  2023-02-27 07:18:18
FM8.vst3                         file   20647136  2022-12-23 03:16:10
Flair.vst3                       file   38466784  2023-02-27 06:55:25
Freak.vst3                       file   38575840  2023-02-27 06:40:26
Guitar Rig 6.vst3                file   79658720  2023-02-14 07:45:52
Komplete Kontrol.vst3            file   60563168  2023-03-21 08:23:06
Kontakt 7.vst3                   file   140070112 2023-02-07 08:52:07
Kontakt.vst3                     file   98187552  2022-03-30 08:53:47
Massive X.vst3                   file   75926240  2022-11-23 11:33:43
Massive.vst3                     file   63396576  2023-03-09 06:14:27
Phasis.vst3                      file   38467808  2023-02-27 06:51:47
RC-20 Retro Color.vst3           file   47133696  2025-07-12 18:39:46
Raum.vst3                        file   38690528  2023-02-27 06:43:42
Replika.vst3                     file   57303264  2023-02-27 06:40:06
Solid Bus Comp.vst3              file   27208416  2023-02-27 07:44:41
Solid Dynamics.vst3              file   28236000  2023-02-27 07:36:53
Solid EQ.vst3                    file   30043360  2023-02-27 07:47:56
SpliceBridge.vst3                file   12881408  2023-08-14 21:31:52
WaveShell1-VST3 11.0_x64.vst3    file   12608808  2023-03-16 16:59:18
WaveShell3-VST3 11.0_x64.vst3    file   12714776  2023-03-16 16:59:18
WaveShell6-VST3 11.0_x64.vst3    file   12927768  2023-03-16 16:59:19
WaveShell9-VST3 11.0_x64.vst3    file   12924696  2023-03-16 16:59:19
Wider.vst3                       file   5746376   2023-03-28 21:09:56
```

Installed dpeq bundle (recursive, 5 entries):
```
D|./Contents
D|./Contents/Resources
D|./Contents/x86_64-win
F|./Contents/Resources/moduleinfo.json                 1091  2026-10-20 18:17:27.336
F|./Contents/x86_64-win/equinox-dpeq-plugin.vst3      6860288 2026-10-20 18:17:27.307
```
Installed dpeq binary sha256 BEFORE: `4cce8df90b136e0a89377d75802028252016a2167640e999dcff180d26a8a523` (≠ S, stale).
Built gated binary sha256 (recomputed): `2dd807cb5e0dd81c5a88f67c0d78c7b0849a5799967665e3af1bea520073b581` (= S).

## Step 2 — R4 delete-then-copy (per-item, no wildcards, neighbours never referenced)
Pre-delete backup of the outgoing bundle to scratch (restore path, not a deliverable): full bundle copied,
backup binary hashes `4cce8df9…` — identical to the live install, so a faithful restore was available.

Delete sequence (each an explicit path; exit code recorded; no globs used anywhere):
```
rm   .../equinox-dpeq-plugin.vst3/Contents/Resources/moduleinfo.json        exit 0
rm   .../equinox-dpeq-plugin.vst3/Contents/x86_64-win/equinox-dpeq-plugin.vst3  exit 0
rmdir .../equinox-dpeq-plugin.vst3/Contents/Resources                       exit 0
rmdir .../equinox-dpeq-plugin.vst3/Contents/x86_64-win                     exit 0
rmdir .../equinox-dpeq-plugin.vst3/Contents                                exit 0
rmdir .../equinox-dpeq-plugin.vst3                                        exit 0
-> CONFIRMED absent: C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3
-> neighbours after deletion: equinox-spatial-plugin.vst3 and all 42 other top-level items still present
```
Copy of the gated bundle (whole bundle, `cp -a`, exit 0) from the path recorded in docs/b2-gate.md to
`C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3`. `cp -a` preserves the build timestamps,
so the installed files carry the gated build's own mtimes (2026-10-22 11:52:36/37).

## Step 3 — hash verification
| item | sha256 |
|---|---|
| installed binary `…\VST3\equinox-dpeq-plugin.vst3\Contents\x86_64-win\equinox-dpeq-plugin.vst3` | `2dd807cb5e0dd81c5a88f67c0d78c7b0849a5799967665e3af1bea520073b581` |
| built binary `…\build-gate-b2r\…\x86_64-win\equinox-dpeq-plugin.vst3` | `2dd807cb5e0dd81c5a88f67c0d78c7b0849a5799967665e3af1bea520073b581` |
| S recorded in docs/b2-gate.md line 24 | `2dd807cb5e0dd81c5a88f67c0d78c7b0849a5799967665e3af1bea520073b581` |
| `Contents/Resources/moduleinfo.json` (installed == built) | `4c50210f0ed22a8c62247fe696efdac9bd5cc1fdef62035d2217006e0de003fd` |

sha256(installed) == sha256(built) == S -> MATCH. `diff -r` over the whole installed bundle vs the built
bundle: no output -> **bundle trees byte-identical** (both files, same 5-entry layout).

## Step 4 — AFTER snapshot + neighbour proof
Re-taken recursive manifest: **134 entries** (89 files, 45 dirs) — same as BEFORE. Top level: **44 items**,
name set identical (diff empty). Full recursive path set identical (diff empty).

Whole-tree diff BEFORE vs AFTER over all 134 manifest entries — exactly 2 changed lines, both inside the
target bundle, sizes unchanged, only mtimes advanced to the gated build's timestamps:
```
99,100c99,100
< F|./equinox-dpeq-plugin.vst3/Contents/Resources/moduleinfo.json                |1091   |2026-10-20 18:17:27.3364325000
< F|./equinox-dpeq-plugin.vst3/Contents/x86_64-win/equinox-dpeq-plugin.vst3      |6860288|2026-10-20 18:17:27.3078938000
---
> F|./equinox-dpeq-plugin.vst3/Contents/Resources/moduleinfo.json                |1091   |2026-10-22 11:52:37.3853106000
> F|./equinox-dpeq-plugin.vst3/Contents/x86_64-win/equinox-dpeq-plugin.vst3      |6860288|2026-10-22 11:52:36.9663886000
```
With the dpeq bundle excluded, the remaining **128 entries** diff empty -> **neighbours byte-identical and
list-unchanged** (sizes AND mtimes preserved: e.g. equinox-spatial-plugin.vst3 dir still Oct 20 22:39,
spx-probe*.vst3.disabled Oct 15/16, all WaveShell/Kontakt/Serum entries untouched).

Honest caveat: the VST3 parent folder's own mtime advanced to 2026-10-22 12:29 as an unavoidable consequence
of removing and re-adding one entry inside it. That is the container directory, not a neighbour plugin item;
no neighbour file or directory entry changed.

## Restoral state
No restore needed — install succeeded. Outgoing bundle retained in scratch at
`C:\Users\ngrod\AppData\Local\hermes\profiles\verifier\cache\scratch\b2install\backup_installed\equinox-dpeq-plugin.vst3`
(sha256 `4cce8df9…`) should a rollback be requested. Scratch files are ephemeral (24h prune); the lists and
diffs above are the durable evidence.

## Side effects
Only: the dpeq VST3 bundle replaced in place; docs/b2-install.md added. No builds, no test executables run,
no src/tests/CMakeLists writes, no DAW launched, no other VST3 item read-for-write beyond listing/hashing.

VERDICT: **PASS** — HEAD gate state verified (docs-only delta, no code drift); delete-then-copy executed
per-item; sha256(installed) == sha256(built) == S = `2dd807cb…`; installed bundle byte-identical to the gated
build; all 43 neighbour top-level items and 128 neighbour manifest entries unchanged.

## SOURCES
- `C:\Users\ngrod\equinox-dpeq\docs\b2-gate.md` — the gate this install consumes: all-green build/battery exits,
  Release binary path, S (line 24), pinned HEAD-under-test (line 5). Read in full before acting.
- `C:\Users\ngrod\equinox-dpeq\review\evidence\_run_b2gate_release.txt` (628 lines) /
  `_run_b2gate_debug.txt` (629 lines) — the battery logs behind the gate's all-green claim (0 FAIL lines).
- `C:\Users\ngrod\equinox-dpeq\HANDOFF.md` lines 18, 112 — canonical installed-bundle location.
- `C:\Users\ngrod\equinox-dpeq\build-gate-b2r\equinox-dpeq-plugin_artefacts\Release\VST3\equinox-dpeq-plugin.vst3\`
  — gated source bundle (binary 6,860,288 B, built 2026-10-22 11:52:36).
- `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3\` — installed result; before/after manifests and
  hashes reproduced inline above.
- `C:\Users\ngrod\AppData\Local\hermes\profiles\verifier\cache\scratch\b2install\` — working snapshots
  (`before_manifest.txt`, `after_manifest.txt`, `before_top.txt`, `after_top.txt`, `neigh.diff` [empty],
  `backup_installed\`) backing the numbers quoted here.
