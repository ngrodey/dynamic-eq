@echo off
REM FIX-DVQ-6 hardening (card t_dab6bf2b): post-battery golden byte-compare gate step.
REM Compares every TRACKED review/evidence golden PNG against HEAD (git's own
REM byte-diff; no harness/tests change). Run after each full battery, both configs.
REM Exit 0 = GOLDENS-CLEAN (HEAD==environment holds; b59bc1ff contract).
REM Exit 1 = GOLDEN-MISMATCH: a real rendering regression (or an undeclared env
REM change) - must be resolved by a deliberate rebase commit (precedents: b59bc1f,
REM 364f786) that names each byte-delta class, or the battery result is invalid.
set REPO=C:\Users\ngrod\equinox-dpeq
git -C "%REPO%" diff --quiet HEAD -- "review/evidence/*.png"
set RC=%ERRORLEVEL%
if %RC%==0 (
  echo GOLDEN_CHECK: CLEAN - all tracked review/evidence goldens byte-match HEAD
) else (
  echo GOLDEN_CHECK: MISMATCH - golden regression detected; offending files:
  git -C "%REPO%" status --porcelain -- review/evidence
)
exit /b %RC%
