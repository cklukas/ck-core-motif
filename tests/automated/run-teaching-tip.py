#!/usr/bin/env python3
"""Build and run the installed-prefix XmTeachingTip fixture."""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--prefix", type=Path, help="installed toolkit prefix")
parser.add_argument("--out", type=Path, help="optional output directory")
args = parser.parse_args()

root = Path(__file__).resolve().parents[2]
prefix_str = str(args.prefix) if args.prefix else os.environ.get("MOTIF_TEST_PREFIX", "")
if not prefix_str:
    raise SystemExit("usage: run-teaching-tip.py --prefix PREFIX [--out OUT] (or MOTIF_TEST_PREFIX=PREFIX)")
prefix = Path(prefix_str).resolve(strict=True)
env = os.environ.copy()
env["LD_LIBRARY_PATH"] = str(prefix / "lib")

def run_in(work_dir: Path) -> None:
    binary = work_dir / "check-teaching-tip"
    subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Werror",
                    "-I" + str(prefix / "include"),
                    str(root / "tests/automated/check-teaching-tip.c"),
                    "-L" + str(prefix / "lib"),
                    "-Wl,-rpath," + str(prefix / "lib"),
                    "-lXm", "-lXt", "-lX11",
                    "-o", str(binary)], check=True, env=env)
    subprocess.run(["xvfb-run", "-a", str(binary)], check=True, env=env)

if args.out is not None:
    out_dir = args.out.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    run_in(out_dir)
else:
    with tempfile.TemporaryDirectory(prefix="teaching-tip-", dir=env.get("TMPDIR")) as tmp:
        run_in(Path(tmp))
