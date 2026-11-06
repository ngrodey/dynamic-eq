# Golden Drift Rebase — review/evidence PNG goldens (DVQ issue 4)

Card **t_12de19ca** (platform-engineer) · 2026-11-06 · issue source: verifier card
**t_ff05b75e** → `docs/dvq-verify.md` §4 issue 4 (LOW) / `docs/dvq-issues.json` issue 4.
This dossier is the single deliberate re-baseline the design expects
(`review/canvas-drag-veil/03-implementation.md` "Environmental note — pre-existing PNG
golden drift": *"Recommend the orchestrator re-baseline these six PNGs once, deliberately,
in a single lane"*; `docs/dvq-verify.md` §4: *"intentional rebase pending"*).

## Scope (six tracked goldens)

| golden | last rendered at commit | HEAD blob before rebase | rebased blob (drift bytes, confirmed deterministic) |
|---|---|---|---|
| review/evidence/u4_s1_bell_static.png | d27a46c | 32484b487f5780c5 | sha256 2772a4ef91b4… |
| review/evidence/u4_s2_bell_dynamic.png | d27a46c | 3fee54ba87f60b29 | sha256 4376d7108edb… |
| review/evidence/u4_s3_lowcut_static.png | d27a46c | ecc39c9a3de00672 | sha256 628a97abb25a… |
| review/evidence/u4_s4_lowcut_dynamic.png | d27a46c | bd98ac4ecf39e623 | sha256 378531607559… |
| review/evidence/u6b_r9_nodes_selected.png | 0876a2a | aac84db57d6e71cd | sha256 229553fa0df6… (matches t_8af305da drill value) |
| review/evidence/u6b_r9_nodes_unselected.png | 0876a2a | c8b57727996352c0 | sha256 d3c9d11e17d6… |

The card title's `u5_a*/qsc` rows were checked: **no tracked u5_a* or qsc PNG is dirty**
(`git status --porcelain -- review/evidence` lists exactly the six M rows above); the qsc
capture files are all untracked new-file captures (AC-F5: "no baseline PNG is edited").

## Root cause

The goldens were committed as captures rendered by the build/host environment of their
capture day (`d27a46c` for u4_s1..4, `0876a2a` for u6b_r9_*). Any later build tree on this
host re-renders those six captures with a few-byte PNG diff — same pixels semantics,
different encoder/render environment. The drift is **environmental, not code-caused**:
t_8af305da's stash drill proved pure-HEAD rendering produces the exact drifted bytes
(`u6b_r9_nodes_selected` sha256 `229553fa…` with and without the parity hunks), i.e. the
canvas parity implementation (dvqfix-2, `888605e`) neither caused nor masks it. The drift
sat dirty in the main tree because the parity acceptance commit deliberately excluded the
foreign drifted goldens (lane hygiene) and no lane owned the rebase — until this card.

## Drill (this card, environment-clean per docs/dvq-verify.md §0 method)

Seed: `git archive` of pristine HEAD `bf4b00f` (dvqfix-1/2/3 all included; zero working-tree
hunks) → scratch tree `C:/Users/ngrod/AppData/Local/Temp/dvq4-rebase`.
Fresh configure (CMake 4.4.4, VS 2022 generator, MSVC 19.35.32217.1) + full Release build:
exit 0, 0 error lines, 13/13 suites + cd-probe linked (14 exes). AC-H4 resolves against the
build's own `_deps/juce-src` tree (dvqfix-3 logic green at HEAD).

- Battery run 1 — all 14 targets exit 0, 0 FAIL lines. The six goldens regenerate
  **byte-identical to the drifted main-tree working files** (all six sha256 equal;
  `u6b_r9_nodes_selected` = `229553fa…` reproduces the t_8af305da drill value exactly).
- Battery run 2 (determinism gate) — every suite stdout byte-identical to run 1
  (14/14, manifest below), the six goldens again byte-identical, `eqx-cd-probe` stdout
  sha256 `27845583fd9c…` — byte-identical to t_8af305da's card double run (69/69).

Conclusion: the drift bytes are the deterministic render set of the current committed
environment, reproduced identically from a pristine HEAD archive in a throwaway tree.
They are therefore the correct new goldens, and the old committed blobs are the stale set.

## Decision

Rebase exactly these six goldens to the deterministic bytes, in one deliberate `gate-`
commit (per the design's expected behavior), so HEAD == environment. After this commit the
main tree stays clean under `git status --porcelain -- review/evidence` after a battery run,
and **any future golden mismatch is a real render regression, not environment noise**.

## Regression protocol (guards against silent masking)

1. Gate runs execute the battery from a pristine-HEAD tree (regate card t_c6ee6b60 step 2/3
   already mandates `git archive HEAD` builds).
2. After any battery run **in the main tree**, `git status --porcelain -- review/evidence`
   must be empty; a non-empty PNG row = regression signal, investigate before merge.
3. Probe stdout goldens remain byte-comparison gates (e.g. cd-probe `27845583fd9c…`);
   PNG goldens are now environment-consistent so byte-comparison is meaningful again.

## SOURCES

- `docs/dvq-verify.md` §0 (seed-HEAD archive method), §4 issue 4 — design/issue record.
- `docs/dvq-issues.json` issue 4 — machine-readable issue, repro + expected.
- `review/canvas-drag-veil/03-implementation.md` §"Environmental note — pre-existing PNG
  golden drift" — t_8af305da stash-drill proof + re-baseline recommendation.
- `review/canvas-drag-veil/00-index.md` addendum — points here (append-only).
- Battery logs (this rebase, pristine HEAD `bf4b00f`, Release):
  `review/evidence/_gate_dvqfix4_eqx-<suite>_run1.txt` / `_run2.txt` (14 suites × 2 runs)
  and `review/evidence/_gate_dvqfix4_manifest.txt` (per-suite exit 0, run1==run2 stdout
  sha256, FAIL-line counts).
- Scratch drill tree: `C:/Users/ngrod/AppData/Local/Temp/dvq4-rebase` (`_configure2.log`,
  `_build_d2.log`, seed marker `.seed_head` = `bf4b00fec6c9117f426ab69b3495ce73c88fe62a`).
