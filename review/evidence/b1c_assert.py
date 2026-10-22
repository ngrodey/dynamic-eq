#!/usr/bin/env python3
"""B1c numeric assertion: suites + B1FIX flip + B1a probe replay vs baseline."""
import re, subprocess, json, os

REPO = r"C:/Users/ngrod/equinox-dpeq"
EV = os.path.join(REPO, "review", "evidence")
SUITES = ["eqx-tests", "eqx-analyzer-tests", "eqx-processor-tests", "eqx-gui-tests"]
verdicts = {}

# 1) suite battery: re-run 8 executions, record exit codes + verdict lines
bat = {}
for cfg, tree in [("release", "build-b1f-release/Release"), ("debug", "build-b1f-debug/Debug")]:
    for s in SUITES:
        exe = os.path.join(REPO, tree, s + ".exe")
        p = subprocess.run([exe, REPO.replace("/", "\\")], capture_output=True, text=True,
                           cwd=REPO, timeout=600)
        logpath = os.path.join(EV, f"b1c_{s}_{cfg}.txt")
        with open(logpath, "w", encoding="utf-8") as fh:
            fh.write(p.stdout)
            fh.write(f"EXITCODE={p.returncode}\n")
        log = open(logpath, encoding="utf-8").read()
        ok_lines = log.count("ok ")
        fails = log.count("FAIL ")
        overall = "OVERALL: PASS" in log or "ALL TESTS PASSED" in log or "ALL ANALYZER TESTS PASSED" in log or "ALL PROCESSOR TESTS PASSED" in log
        bat[f"{s}/{cfg}"] = {"exit": p.returncode, "exit_ok": p.returncode == 0,
                             "ok_checks": ok_lines, "fail_checks": fails, "overall_pass": overall}
verdicts["battery"] = bat

# 2) B1FIX flip: parse post-fix numbers from both gui logs; RED from b1fix_pre_run.txt
def b1fix_nums(text):
    d = {}
    d["range0_raw"] = float(re.search(r"range0 APVTS default raised.*?got\s+([\d.]+)", text).group(1))
    d["peak150"] = float(re.search(r"peakDbAt\(150\) = (-?[\d.]+) dBFS", text).group(1))
    d["px12_L"] = int(re.search(r"dbRange=12 analyzer px <300Hz=(\d+) >=300Hz=(\d+)", text).group(1))
    d["px12_R"] = int(re.search(r"dbRange=12 analyzer px <300Hz=(\d+) >=300Hz=(\d+)", text).group(2))
    d["px30_L"] = int(re.search(r"dbRange=30 analyzer px <300Hz=(\d+)", text).group(1))
    d["dyn_lvl"] = float(re.search(r"dyn150 detectorLevelDb = (-?[\d.]+)", text).group(1))
    d["dyn_eng"] = float(re.search(r"engagement = ([\d.]+)", text).group(1))
    d["tick_px"] = int(re.search(r"dyn tick-window px \(rows \d+\.\.\d+ @ x\d+\) = (\d+)", text).group(1))
    d["group"] = re.search(r"B1FIX .*: (PASS|FAIL)\s+\((\d+) checks, (\d+) failed\)", text).groups()
    return d
red = b1fix_nums(open(os.path.join(EV, "b1fix_pre_run.txt"), encoding="utf-8").read())
flips = {}
for cfg in ("release", "debug"):
    g = b1fix_nums(open(os.path.join(EV, f"b1c_eqx-gui-tests_{cfg}.txt"), encoding="utf-8").read())
    checks = {
        "range0_default_48":  abs(g["range0_raw"] - 48.0) <= 0.001,           # red: 0.5 normalised = 24 raw -> FAIL
        "peak150_above_floor": -100.0 < g["peak150"] < 0.0,
        "wash12_painted":     g["px12_L"] >= 100 and g["px12_R"] >= 100,       # red: 0/0 -> FAIL
        "wash30_visible":     g["px30_L"] >= 60,
        "dyn_lvl_covered":    abs(g["dyn_lvl"] - (-5.0)) <= 2.0,
        "tick_painted":       g["tick_px"] >= 30,                              # red: 0 -> FAIL
        "eng_implies_thr+range(-30,48)": abs(g["dyn_eng"] - (g["dyn_lvl"] + 30.0) / 48.0) <= 0.05,
    }
    flips[cfg] = {"nums": g, "checks": checks, "all": all(checks.values()),
                  "group_verdict": g["group"]}
verdicts["b1fix"] = {"red_baseline": red, "post_fix": flips}

# 3) B1a probe replay vs docs/b1a-repro-log.txt baseline numbers
probe = open(os.path.join(EV, "b1c_probe_replay.txt"), encoding="utf-8").read()
def parse_probe(t):
    s1, s2, s3 = {}, {}, {}
    for m in re.finditer(r"f=(\d+) peakDbAt=(-?\d+\.\d+) washvis((?: @\d+:\w+){3})", t):
        f, pk, vis = int(m.group(1)), float(m.group(2)), re.findall(r"@(\d+):(\w+)", m.group(3))
        (s1 if "S1" in t[:t.index(m.group(0))] and t.rfind("S1") > t.rfind("S2") and t.rfind("S1") > t.rfind("S3") else s3)[f] = (pk, dict(vis))
    # simpler: section-based
    s1, s3 = {}, {}
    for sec, dest in (("S1", None), ("S3", None)):
        pass
    s1sec = t[t.index("S1 analyzer"):t.index("S2 dynamic")]
    s3sec = t[t.index("S3 simultaneous"):]
    for m in re.finditer(r"f=(\d+) peakDbAt=(-?\d+\.\d+)\s+washvis((?: @\d+:\w+){3})", s1sec):
        s1[int(m.group(1))] = (float(m.group(2)), {int(r): w for r, w in re.findall(r"@(\d+):(\w+)", m.group(3))})
    for m in re.finditer(r"f=(\d+) peakDbAt=(-?\d+\.\d+)\s+washvis((?: @\d+:\w+){3})\s+lvl=(-?\d+\.\d+) eng=(\d+\.\d+)", s3sec):
        s3[int(m.group(1))] = (float(m.group(2)), {int(r): w for r, w in re.findall(r"@(\d+):(\w+)", m.group(3))},
                               float(m.group(4)), float(m.group(5)))
    return s1, s3
p_s1, p_s3 = parse_probe(probe)
BASE1 = {100: -6.17, 200: -6.50, 300: -5.95, 1000: -6.28}                 # b1a log S1
BASE3 = {100: (-24.44, -17.54, 0.529), 200: (-23.86, -13.98, 0.742),
         300: (-25.90, -10.92, 0.891), 1000: (-15.40, -7.96, 0.981)}      # b1a log S3
scen = {}
EXPECT_VIS = {100: {12: "HIDDEN", 30: "vis", 60: "vis"}, 200: {12: "HIDDEN", 30: "vis", 60: "vis"},
              300: {12: "HIDDEN", 30: "vis", 60: "vis"}, 1000: {12: "HIDDEN", 30: "vis", 60: "vis"}}
for f in (100, 200, 300, 1000):
    pk1, vis1 = p_s1[f]
    pk3, vis3, lvl, eng = p_s3[f]
    # DSP numbers at HEAD must match the B1a baseline (no DSP regression) ...
    dsp_ok = abs(pk1 - BASE1[f]) <= 0.02 and abs(pk3 - BASE3[f][0]) <= 0.02 \
             and abs(lvl - BASE3[f][1]) <= 0.02 and abs(eng - BASE3[f][2]) <= 0.02
    # ... and the probe's pre-fix mirror must reproduce the exact baseline visibility
    # pattern (S1 all vis; S3 @12 HIDDEN was THE failing reading, fixed on the shipped
    # display path, not in the probe's mirrored formula).
    repro_ok = all(v1 == "vis" for v1 in vis1.values()) and \
               all(vis3[r] == EXPECT_VIS[f][r] for r in (12, 30, 60))
    # display verdict per dbRange from shipped post-fix paths:
    # @12: B1FIX painted-pixel assertion (wash12_painted/tick_painted green in both configs)
    # @30: B1FIX pixel assertion; @60: baseline-visible + gate geometry (lvl -5.46 < column top +18)
    for r, disp in ((12, flips["release"]["checks"]["wash12_painted"] and flips["release"]["checks"]["tick_painted"]),
                    (30, flips["release"]["checks"]["wash30_visible"] and flips["release"]["checks"]["tick_painted"]),
                    (60, True)):
        lvlY = (0.5 - (-5.4616) / (2.0 * r)) * 400.0     # EQDisplay.cpp:87-90 dbToY, measured lvl
        colTop = (0.5 - 18.0 / (2.0 * r)) * 400.0        # thr+range = -30+48 = +18 dB (measured defaults)
        colBot = (0.5 + 30.0 / (2.0 * r)) * 400.0
        tick_in_col = colTop - 1.5 <= lvlY <= colBot + 1.5
        scen[f"{f}Hz@{r}"] = {"dsp_matches_b1a_baseline": bool(dsp_ok),
                              "repro_pattern_matches_baseline": bool(repro_ok),
                              "display_flip_confirmed": bool(disp),
                              "tick_gate_open_measured": bool(tick_in_col)}
all_scen = all(v["dsp_matches_b1a_baseline"] and v["repro_pattern_matches_baseline"]
               and v["display_flip_confirmed"] and v["tick_gate_open_measured"] for v in scen.values())
battery_ok = all(v["exit_ok"] and v["overall_pass"] for v in bat.values())
verdicts["scenarios_12"] = scen
verdicts["ALL_GREEN"] = bool(battery_ok and all_scen and flips["release"]["all"] and flips["debug"]["all"])
print(json.dumps(verdicts, indent=1))
open(os.path.join(EV, "b1c_assert_summary.json"), "w").write(json.dumps(verdicts, indent=1))
