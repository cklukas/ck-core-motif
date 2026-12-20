#!/usr/bin/env python3
"""Verify installed-prefix XmMessageBox SVG vs XmInstallImage/XBMLANGPATH precedence."""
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

source = Path(__file__).resolve().parent / "check-dialog-icon-precedence.c"
binary = results / "check-dialog-icon-precedence"

cc = shlex.split(os.environ.get("CC", "cc"))
base_env = dict(
    os.environ,
    TMPDIR=str(tmp),
    LC_ALL="C.UTF-8",
    LD_LIBRARY_PATH=str(prefix / "lib"),
)
for var in ("XBMLANGPATH", "XMICONSEARCHPATH", "XMICONBMSEARCHPATH"):
    base_env.pop(var, None)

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
    "-o",
    str(binary),
]
comp = subprocess.run(
    compile_cmd, env=base_env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True
)
(results / "compile.log").write_text(comp.stdout)
if comp.returncode != 0:
    print(comp.stdout, end="", file=sys.stderr)
    sys.exit(comp.returncode)

custom_dir = results / "custom-icons"
custom_dir.mkdir(exist_ok=True)
(custom_dir / "xm_error").write_text(
    "#define custom_width 19\n"
    "#define custom_height 19\n"
    "static unsigned char custom_bits[] = {\n"
    "  0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07,\n"
    "  0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07,\n"
    "  0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07,\n"
    "  0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07,\n"
    "  0xff,0xff,0x07, 0xff,0xff,0x07, 0xff,0xff,0x07\n"
    "};\n",
    encoding="utf-8",
)

cases = [
    ("default", {}),
    ("poison", {}),
    ("install", {}),
    ("xbmlangpath", {"XBMLANGPATH": str(custom_dir) + "/%B"}),
    ("xmiconsearchpath", {"XMICONSEARCHPATH": str(custom_dir) + "/%B"}),
    ("xbmlangpath-poison", {"XBMLANGPATH": str(custom_dir) + "/%B"}),
]

for mode, extra_env in cases:
    env = dict(base_env, **extra_env)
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

print("PASS dialog icon precedence: default SVG, cache-poisoning resistance, XmInstallImage, XBMLANGPATH, XMICONSEARCHPATH")
