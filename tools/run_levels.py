"""level_check, and wet_check in eight parts side by side.   python tools/run_levels.py [library] [--exempt "a,b"]"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve()
lib = str(root / (sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else "build/native/pawnz.dll"))
wet, level = root / "build/wet_check.exe", sdk / "briefs/level_check.exe"
spare = sys.argv[sys.argv.index("--exempt"):][:2] if "--exempt" in sys.argv else []
if not wet.exists():                                             # its own copy: --part came with this version of the tool
    sys.path.insert(0, str(sdk / "tools"))
    from build import find_zig
    hand = Path(os.environ.get("GC_HANDBOOK", sdk / "plugins/GreasyCratez-Handbook"))
    subprocess.run(find_zig() + ["c++", "-std=c++17", "-O2", "-I" + str(sdk / "framework"), str(hand / "tools/wet_check.cpp"), "-o", str(wet)], check=True)
jobs = [[str(wet), lib, "--part", "%d/8" % k] + spare for k in range(8)] + [[str(level), lib]]
with ThreadPoolExecutor(9) as ex:
    out = [r.stdout.decode(errors="replace") for r in ex.map(lambda j: subprocess.run(j, stdout=subprocess.PIPE), jobs)]
rows = [q for t in out[:8] for q in t.splitlines() if re.search(r"(PASS|WARN|FAIL|EXEMPT)( |$)", q) and "rows:" not in q]
rows = sorted({q for q in rows if not q.startswith("(load")} | set([q for q in rows if q.startswith("(load")][:1]))
bad = [q for q in rows if "FAIL" in q]
print("\n".join(q[:175] for q in rows if " PASS" not in q))
print("mix check: %d rows, %d PASS, %d FAIL" % (len(rows), sum(" PASS" in q for q in rows), len(bad)))
for q in out[8].splitlines():
    m = re.match(r"(.{26}) pluck\s+(\S+) dB\s+pad\s+(\S+) dB", q)
    if m and not -5 <= (float(m[2]) + float(m[3])) / 2 <= 2.5:
        print("level:", q)
        bad.append(q)
print(out[8].splitlines()[-1])
sys.exit(2 if bad or not rows else 0)
