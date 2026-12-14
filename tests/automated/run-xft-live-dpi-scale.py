#!/usr/bin/env python3
"""Verify live Xft XmRenderTable DPI rescaling across Classic and Modern profiles."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--display", help="existing non-XLibre XRandR >= 1.2 display")
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    out = args.out.resolve()
    if out.exists():
        parser.error("--out must be a fresh directory")
    out.mkdir(parents=True)

    src_root = Path(__file__).resolve().parents[2]
    fixture = src_root / "tests/automated/check-xft-live-dpi-scale.c"
    binary = out / "check-xft-live-dpi-scale"

    cmd = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-g",
        f"-I{prefix / 'include'}",
        f"-I{src_root / 'lib/Xm'}",
        str(fixture),
        f"-L{prefix / 'lib'}",
        f"-Wl,-rpath,{prefix / 'lib'}",
        "-lXm", "-lXt", "-lXrandr", "-lX11", "-lm",
        "-o", str(binary),
    ]
    subprocess.run(cmd, check=True)

    env = dict(
        os.environ,
        LC_ALL="C.UTF-8",
        TMPDIR=str(out),
        LD_LIBRARY_PATH=str(prefix / "lib"),
    )
    for k in ("DISPLAY", "WAYLAND_DISPLAY", "CK_MOTIF_BACKEND", "LD_PRELOAD"):
        env.pop(k, None)

    if args.display:
        env["DISPLAY"] = args.display
        run_cmd = [str(binary)]
    else:
        xvfb_run = shutil.which("xvfb-run")
        if not xvfb_run:
            print("SKIP xft live DPI fixture requires xvfb-run or --display")
            return 77
        run_cmd = [xvfb_run, "-a", "-s", "-screen 0 1280x1440x24", str(binary)]

    res = subprocess.run(run_cmd, env=env, capture_output=True, text=True, timeout=30)
    (out / "run.log").write_text(res.stdout + res.stderr)
    if res.returncode == 77:
        print(res.stdout.strip())
        return 77
    expected = "PASS live Xft XmRenderTable DPI rescaling across Classic and Modern profiles"
    if res.returncode != 0 or expected not in res.stdout:
        print(res.stdout + res.stderr, file=sys.stderr)
        return res.returncode or 1
    print(expected)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
