#!/usr/bin/env python3
"""Verify re-entrant XmDragCancel and source teardown during DragC FinishAction."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("prefix", type=Path)
parser.add_argument("results", type=Path)
args = parser.parse_args()

prefix = args.prefix.resolve(strict=True)
results = args.results.resolve()
results.mkdir(parents=True, exist_ok=True)
tmp = results / "tmp"
tmp.mkdir(exist_ok=True)

source = Path(__file__).resolve().parent / "check-dnd-finish-reentrancy.c"
binary = results / "check-dnd-finish-reentrancy"

cc = shlex.split(os.environ.get("CC", "cc"))
env = dict(
    os.environ,
    TMPDIR=str(tmp),
    LC_ALL="C.UTF-8",
    LD_LIBRARY_PATH=str(prefix / "lib"),
)

compile_cmd = [
    *cc,
    "-std=c11",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-O1",
    "-g",
    "-I" + str(prefix / "include"),
    str(source),
    "-L" + str(prefix / "lib"),
    "-Wl,-rpath," + str(prefix / "lib"),
    "-lXm",
    "-lXt",
    "-lX11",
    "-lXtst",
    "-o",
    str(binary),
]
comp = subprocess.run(
    compile_cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True
)
(results / "compile.log").write_text(comp.stdout)
if comp.returncode != 0:
    print(comp.stdout, end="", file=sys.stderr)
    sys.exit(comp.returncode)

for mode in ("cancel-in-top-leave", "destroy-source-in-site-leave", "cancel-in-drop"):
    run = subprocess.run(
        ["xvfb-run", "-a", "timeout", "15s", str(binary), mode],
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    (results / f"run-{mode}.log").write_text(run.stdout)
    print(run.stdout, end="")
    if run.returncode != 0:
        sys.exit(run.returncode)

print("PASS DragC FinishAction re-entrancy: cancel-in-top-leave, destroy-source-in-site-leave, cancel-in-drop")
