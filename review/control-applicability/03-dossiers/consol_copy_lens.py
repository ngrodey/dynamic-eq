import re

ROOT = "C:/Users/ngrod/equinox-dpeq/review"

def quoted(path):
    out = []
    for line in open(path, encoding="utf-8"):
        out += re.findall(r"'([^']*)'", line)
    return out

# --- DR matrix: canonical veil strings ---
dr = [s for s in quoted(f"{ROOT}/dim-reason-cue/02-copy-matrix.md")
      if ": N/A \u2014" in s]
dr_u = sorted(set(dr))
print(f"DR canonical veil strings: unique={len(dr_u)} max_chars={max(map(len, dr_u))}")

# accessibility mirror description examples
dm = [s for s in quoted(f"{ROOT}/dim-reason-cue/02-copy-matrix.md")
      if ": not applicable \u2014" in s]
print(f"DR AT description examples: unique={len(set(dm))}")

# --- CC coupling copy ---
cc_new = [s for s in quoted(f"{ROOT}/q-slope-coupling-cue/02-coupling-copy.md")
          if s.startswith(("Slope: Q joins", "Slope couples", "Q available"))]
cc_new_u = sorted(set(cc_new))
cc_all = sorted(set(dr_u + cc_new_u))
print(f"CC new strings: unique={len(cc_new_u)} max_chars={max(map(len, cc_new_u))}")
print(f"CC total incl. veil reuses: unique={len(cc_all)} max_chars={max(map(len, cc_all))}")
for s in cc_new_u:
    print(f"  CC {len(s):3d} {s}")

# --- FT selector sentence ---
ft = []
for line in open(f"{ROOT}/flat-tilt-single-dial/01-decision.md", encoding="utf-8"):
    m = re.search(r"Flat Tilt spans [^\|]*Nyquist[^\|]*Gain", line)
    if m:
        ft.append(m.group(0).strip().strip("*"))
ft_u = sorted(set(ft))
for s in ft_u:
    print(f"FT selector: len={len(s)} {s}")

# --- combined lane copy budget ---
combined = dr_u + cc_new_u + ft_u
print(f"CONSOLIDATED copy inventory: unique={len(combined)} max_chars={max(map(len, combined))} budget=90 violations={sum(1 for s in combined if len(s) > 90)}")
