#!/usr/bin/env python3
"""Verify XmTextField with Xft measures and renders text in C and C.UTF-8 locales."""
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
    parser.add_argument("--display", help="existing X11 display")
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    out = args.out.resolve()
    if out.exists():
        parser.error("--out must be a fresh directory")
    out.mkdir(parents=True)

    src_root = Path(__file__).resolve().parents[2]
    fixture = src_root / "tests/automated/check-textfield-c-locale-xft.c"
    binary = out / "check-textfield-c-locale-xft"

    cmd = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-g",
        f"-I{prefix / 'include'}",
        str(fixture),
        f"-L{prefix / 'lib'}",
        f"-Wl,-rpath,{prefix / 'lib'}",
        "-lXm", "-lXt", "-lX11",
        "-o", str(binary),
    ]
    subprocess.run(cmd, check=True)

    logs = []
    for loc in ("C", "C.UTF-8"):
        env = dict(
            os.environ,
            LC_ALL=loc,
            LANG=loc,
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
                print("SKIP XmTextField C-locale Xft fixture requires xvfb-run or --display")
                return 77
            run_cmd = [xvfb_run, "-a", "-s", "-screen 0 1024x768x24", str(binary)]

        res = subprocess.run(run_cmd, env=env, capture_output=True, text=True, timeout=30)
        logs.append(f"=== LC_ALL={loc} (rc={res.returncode}) ===\n{res.stdout}{res.stderr}\n")
        if res.returncode != 0 or "PASS XmTextField Xft C-locale" not in res.stdout:
            (out / "run.log").write_text("".join(logs))
            print(f"FAIL under LC_ALL={loc}:\n{res.stdout}{res.stderr}", file=sys.stderr)
            return res.returncode or 1

    (out / "run.log").write_text("".join(logs))
    print("PASS XmTextField Xft renders non-blank text in C and C.UTF-8 locales")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
