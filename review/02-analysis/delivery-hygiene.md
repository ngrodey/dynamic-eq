# L2 — Delivery & Repo Hygiene (P-7, P-8, P-9, P-10)

## P-8 — No git repo  [HIGH — do first]
`C:/Users/ngrod/equinox-dpeq` has no `.git` (live check; corroborated by HANDOFF L39 and the umbrella
gate). Every fix on this board touches shared files in a shared-dir workspace with no worktree
isolation; without VCS there is no diff review, no rollback, and the Editor.h/.cpp serialization rule
is enforced only by card-chaining discipline. **B1 is the hard prerequisite for every other card.**

## P-7 — Installed VST3 is stale  [HIGH — final gate]
- Installed: `C:\Program Files\Common Files\VST3\equinox-dpeq-plugin.vst3` → 2026-10-15 06:39.
- Newest Release artefact on disk: `build/equinox-dpeq-plugin_artefacts/Release/VST3/equinox-dpeq-plugin.vst3`
  → 2026-10-13 12:30 (older still; post-10-15 work was Debug-only).
- Consequence: **any fix that lands (palette, spectral fixes, UI fixes) is invisible to the user's
  Ableton until a Release rebuild + reinstall.** The install step itself is documented (README L131);
  note the installed copy is a *directory* under Common Files\VST3.
- V2 owns rebuild + reinstall + timestamp verification. Until V2 completes, "the product works" is
  unverifiable in-host regardless of what the repo contains.
- **CLOSED 2026-10-20 by V2 (t_bb5a39a7):** clean Debug+Release rebuild from pinned `f18a585`
  (worktree `.worktrees/v2-gate`), all suites green both configs (logs in `review/evidence/v2-delivery/`),
  Release bundle reinstalled **2026-10-20 09:22** (dll sha256 `06046b28…077c5`; stale bundle backed up to
  `build/backup-installed-20261015.vst3/`). P-7 core-fixes gate done; a **second** reinstall follows via
  V3 (t_cc341dae) after the polish chain (U2b `8709099`, U4, U3b, U5, U6, EQX-ARC-1).
- **CLOSED 2026-10-20 by V3 (t_cc341dae) — FINAL install:** full polish chain built from pinned
  `09fc2fa` (worktree `.worktrees/v3-gate`; clean Debug+Release both exit 0, zero errors), 11-suite
  battery **22/22 exit 0** in both configs (logs `review/evidence/v3-delivery/`), Release bundle
  reinstalled **2026-10-20 18:17** (dll sha256 `4cce8df9…a523` byte-identical to the pinned artefact;
  V2's install backed up to `build/backup-installed-20261020-v2.vst3/`). Settled HEAD `519c36e` differs
  from the pin by review evidence only. The DAW now carries core fixes + the full UI polish chain; the
  USER-side Ableton checklist is stated once in HANDOFF.md for this final artifact.

## P-9 — Scratch cruft  [LOW]
- `scratch_min2.cpp` at repo root (10-18 mono-segfault repro — historically valuable, not build-integrated).
- `build/Debug/eqx-min.exe` (leftover from that session).
- Stray probe output dir created by this review: `C:\c\Users\ngrod\AppData\Local\hermes\profiles\technical-architect\cache\scratch\p1probe\build\Debug\`
  (MSYS path quirk during the P-1 spike; contains ONLY probe build artifacts; safe to delete).
- B1 deletes all three and adds `.gitignore` (build/, .cache/, *.log, scratch artifacts).

## P-10 — No GUI verification capability  [HIGH for UI lane]
No Standalone target, no GUI tests — see `ui-issues.md` and `test-coverage.md`. V1 builds the harness
before V2's final QA so UI fixes have machine-checkable evidence rather than manual Ableton poking.
Standing policy: **no Reaper**; Ableton in-host verification is a user action (documented in V2 handoff).

## SOURCES
- Live timestamps: `review/03-dossiers/evidence.md` §2-§3
- `README.md` L131 (install flow), `HANDOFF.md` L39 (no git)
- Umbrella t_7edad392 comment 96 + metadata (stale VST3, cruft, hotspot list)
