"""Full standalone build and verification pipeline for GreasyCratez Pawnz.

    python tools/build_all.py 

Order: parameter contract -> programs -> DSP probe -> native build (params.json) -> skin over the baked plates ->
logo check -> full SDK build (native + arm32 + arm64 + validator) -> host_sim, preset_report_check,
level_check and wet_check (run_levels.py) side by side -> preview_ui -> package zip. The plates and shelves (render_plates.py, render_shelf.py, Blender) are checked in, and so is Content/pawnz.irs (irs.py).
"""
import json
import os
import shutil
import subprocess
import sys
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parents[1]
os.chdir(root)
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve()
hand = Path(os.environ.get("GC_HANDBOOK", sdk / "plugins/GreasyCratez-Handbook"))
py = sys.executable


def run(*args, log=None, env=None):
    print(">", *args, flush=True)
    r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)
    text = r.stdout.decode(errors="replace")
    print(text, flush=True)
    if log:
        Path("build/" + log).write_text(text, encoding="utf-8")
    r.check_returncode()
    return text


def main():
    ext = ".exe" if os.name == "nt" else ""
    dll = "build/native/pawnz." + ("dll" if ext else "dylib" if sys.platform == "darwin" else "so")
    sim = sdk / ".sdk-tools" / ("host_sim" + ext)
    report = sdk / ".sdk-tools" / ("preset_report_check" + ext)
    Path("build").mkdir(exist_ok=True)

    run(py, "tools/panel.py")
    run(py, "tools/bank.py")
    run(py, "tools/run_probe.py", log="probe.log")                # its parts side by side, the CPU part alone

    shutil.rmtree("skins", ignore_errors=True)
    run(py, str(sdk / "tools/build.py"), str(root), "--target", "native", log="native.log")
    run(py, "tools/make_skin.py", "build/params.json", "skins", "--preview", "docs/skin-preview", log="skin.log")

    if (hand / "tools/logo_check.py").exists():
        run(py, str(hand / "tools/logo_check.py"), str(root))

    run(py, str(sdk / "tools/build.py"), str(root), log="sdk.log")
    jobs = [((str(sim), dll, "test", "--wav", "build/test.wav"), "host.log")]
    if report.exists():
        jobs.append(((str(report), dll), "preset.log"))
    if (sdk / "briefs" / ("level_check" + ext)).exists():
        jobs.append(((py, "tools/run_levels.py", dll), "level.log"))
    else:
        print("not here, run before a release: level_check, wet_check")
    with ThreadPoolExecutor(4) as pool:                            # they do not share anything
        list(pool.map(lambda j: run(*j[0], log=j[1]), jobs))

    run(py, str(sdk / "tools/preview_ui.py"), str(root), log="preview.log")
    dest = root / "docs/skin-preview/sdk"
    dest.mkdir(exist_ok=True, parents=True)
    for path in Path("build/preview").glob("TUI*.png"):
        shutil.copy(path, dest)

    run(py, str(sdk / "tools/package.py"), str(root))
    ver = json.loads(Path("plugin.json").read_text(encoding="utf-8"))["version"]
    with zipfile.ZipFile("dist/pawnz-%s-mpc.zip" % ver) as z:
        assert z.testzip() is None
        for arch in ("arm32", "arm64"):
            assert any(n.endswith("VST/pawnz-%s.so" % arch) for n in z.namelist())
    print("Pawnz standalone build and tests complete.")


if __name__ == "__main__":
    main()
