#!/usr/bin/env python3
"""Qualify Periodic's actual startup/UIL hierarchy against an explicit build."""
import argparse
import datetime
import hashlib
import json
import os
import re
from pathlib import Path
import select
import signal
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--build", type=Path, required=True)
parser.add_argument("--out", type=Path, required=True)
args = parser.parse_args()
if not args.build.is_absolute() or not args.out.is_absolute() or args.out.exists():
    parser.error("build must be absolute and out must be a fresh absolute directory")
root = Path(__file__).resolve().parents[2]
build = args.build.resolve(strict=True)
out = args.out
out.mkdir(parents=True)
(out / "tmp").mkdir()
(out / "app-defaults").mkdir()
# Install the old resource file under its real class to prove class isolation.
(out / "app-defaults/XmdPeriodic").write_bytes((root / "demos/programs/periodic/XmdPeriodic.ad").read_bytes())
env = dict(os.environ, TMPDIR=str(out / "tmp"),
    LD_LIBRARY_PATH=":".join(str(build / p) for p in ("lib/Mrm/.libs", "lib/Xm/.libs")),
    XFILESEARCHPATH=str(out / "app-defaults/%N"), XUSERFILESEARCHPATH=str(out / "missing/%N"))
env["PERIODIC_EXPECT_SVG"] = "1" if re.search(
    r"^#define SVG_SUPPORTED 1$", (build / "include/config.h").read_text(), re.M) else "0"
for key in ("LD_PRELOAD", "LD_AUDIT", "XENVIRONMENT", "XAPPLRESDIR", "UIDPATH"):
    env.pop(key, None)
def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()
sources = [root / "tests/automated/check-periodic-appearance.c", root / "demos/programs/periodic/periodic.c",
    root / "demos/programs/periodic/periodic.uil", root / "demos/programs/periodic/periodic_l.uil",
    root / "demos/programs/periodic/periodic_layout.c",
    root / "demos/programs/periodic/periodic_layout.h", root / "demos/programs/periodic/periodic_font.c", root / "demos/programs/periodic/periodic_font.h", root / "demos/programs/periodic/periodic_actions.c", root / "demos/programs/periodic/periodic_actions.h", root / "lib/Xm/Appearance.c", root / "lib/Xm/List.c", root / "lib/Xm/XmString.c", Path(__file__)]
libraries = [(build / p).resolve(strict=True) for p in ("lib/Mrm/.libs/libMrm.so", "lib/Xm/.libs/libXm.so")]
receipt = {"started_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
    "sources": {str(p): digest(p) for p in sources},
    "libraries": {str(p): digest(p) for p in libraries},
    "uid_sha256": digest(build / "demos/programs/periodic/periodic.uid"),
    "steps": [], "success": False}
binary = out / "check-periodic-appearance"
cwd = build / "demos/programs/periodic"
def run(name, command, expect=0, directory=cwd):
    start = time.monotonic()
    with (out / (name + ".log")).open("w") as log:
        p = subprocess.Popen([str(x) for x in command], env=env, cwd=directory,
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try: code = p.wait(timeout=60)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            p.wait()
            code = 124
    receipt["steps"].append({"name": name, "command": [str(x) for x in command],
        "exit": code, "expected": expect, "seconds": time.monotonic() - start})
    output = (out / (name + ".log")).read_text()
    if code != expect or "Attempt to change XmNshadowThickness" in output:
        raise RuntimeError(output)
    print("PASS", name, flush=True)
server = None
read_fd, write_fd = os.pipe()
try:
    use_xft = bool(re.search(r"^#define USE_XFT 1$", (build / "include/config.h").read_text(), re.M))
    font_flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "xft", "fontconfig"], text=True).split() if use_xft else []
    run("compile", ["cc", "-DHAVE_CONFIG_H", "-I" + str(build / "include"), "-std=c11", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror", "-O2",
        "-I" + str(build / "lib"), "-I" + str(root / "lib"), sources[0], root / "demos/programs/periodic/periodic_layout.c", root / "demos/programs/periodic/periodic_font.c", root / "demos/programs/periodic/periodic_actions.c",
        "-L" + str(libraries[0].parent), "-L" + str(libraries[1].parent),
        "-lMrm", "-lXm", "-lXt", "-lX11", "-lXtst", "-lm", "-o", binary] + font_flags)
    run("link", ["ldd", binary])
    for library in libraries:
        if str(library.parent) not in (out / "link.log").read_text():
            raise RuntimeError("fixture did not load the selected cohort")
    with (out / "xserver.log").open("w") as log:
        server = subprocess.Popen(["Xvfb", "-displayfd", str(write_fd), "-screen", "0", "4800x3800x24",
            "-nolisten", "tcp", "-ac"], env=env, pass_fds=(write_fd,), stdout=log, stderr=subprocess.STDOUT)
    os.close(write_fd); write_fd = -1
    ready_bytes = b""
    deadline = time.monotonic() + 15
    while not ready_bytes.endswith(b"\n"):
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([read_fd], [], [], remaining)[0]:
            raise RuntimeError("Xvfb did not become ready")
        chunk = os.read(read_fd, 64)
        if not chunk: raise RuntimeError("Xvfb closed its readiness pipe")
        ready_bytes += chunk
    display = ready_bytes.decode().strip()
    if not display.isdigit(): raise RuntimeError("invalid Xvfb ready response")
    env["DISPLAY"] = ":" + display
    large_font_opts = (
        ["-xrm", "*renderTable: rt",
         "-xrm", "*renderTable.rt.fontType: FONT_IS_XFT",
         "-xrm", "*renderTable.rt.fontName: sans-serif",
         "-xrm", "*renderTable.rt.fontSize: 16"]
        if use_xft else
        ["-xrm", "*fontList: -*-helvetica-medium-r-normal--22-*-*-*-*-*-*-*"]
    )
    matrix = (
        ("geometry", ["-geometry", "800x600+20+20"], "geometry", "modern-light", "comfortable", "1.0", False),
        ("light", [], "light", "modern-light", "comfortable", "1.0", False),
        ("dark", ["--appearance", "modern-dark"], "dark", "modern-dark", "comfortable", "1.0", False),
        ("contrast", ["--appearance", "high-contrast"], "contrast", "high-contrast", "comfortable", "1.0", False),
        ("compact", ["--density", "compact"], "compact", "modern-light", "compact", "1.0", False),
        ("dark-compact", ["--appearance", "modern-dark", "--density", "compact"], "dark", "modern-dark", "compact", "1.0", False),
        ("contrast-compact", ["--appearance", "high-contrast", "--density", "compact"], "contrast", "high-contrast", "compact", "1.0", False),
        ("scaled-1.5", ["-xrm", "Xft.dpi: 144"], "scaled", "modern-light", "comfortable", "1.5", False),
        ("scaled-1.5-compact", ["--density", "compact", "-xrm", "Xft.dpi: 144"], "compact", "modern-light", "compact", "1.5", False),
        ("scaled-2.0", ["-xrm", "Xft.dpi: 192"], "light", "modern-light", "comfortable", "2.0", False),
        ("scaled-2.0-compact", ["--density", "compact", "-xrm", "Xft.dpi: 192"], "compact", "modern-light", "compact", "2.0", False),
        ("scaled-2.0-dark", ["--appearance", "modern-dark", "-xrm", "Xft.dpi: 192"], "dark", "modern-dark", "comfortable", "2.0", False),
        ("scaled-3.0", ["-xrm", "Xft.dpi: 288"], "light", "modern-light", "comfortable", "3.0", False),
        ("scaled-3.0-compact", ["--density", "compact", "-xrm", "Xft.dpi: 288"], "compact", "modern-light", "compact", "3.0", False),
        ("large-font", large_font_opts, "large-font", "modern-light", "comfortable", "1.0", True),
        ("classic", ["--appearance", "classic"], "classic", "classic", "comfortable", "1.0", False),
        ("historical", ["--historical-resources"], "historical", "classic", "comfortable", "1.0", False),
        ("override", ["-xrm", "*pushButton.background: #006644"], "override", "modern-light", "comfortable", "1.0", False),
        ("inherited-dark", ["-xrm", "ckCoreMotif.appearanceProfile: modern-dark"], "dark", "modern-dark", "comfortable", "1.0", False),
        ("inherited-classic", ["-xrm", "ckCoreMotif.appearanceProfile: classic"], "classic", "classic", "comfortable", "1.0", False),
        ("inherited-compact", ["-xrm", "ckCoreMotif.appearanceDensity: compact"], "compact", "modern-light", "compact", "1.0", False),
    )
    base_font_height = None
    for mode, options, expect_key, prof, dens, scale, is_large in matrix:
        env["PERIODIC_EXPECT"] = expect_key
        env["PERIODIC_EXPECT_PROFILE"] = prof
        env["PERIODIC_EXPECT_DENSITY"] = dens
        env["PERIODIC_EXPECT_SCALE"] = scale
        env["PERIODIC_EXPECT_LARGE_FONT"] = "1" if is_large else "0"
        env["PERIODIC_PRINT_BASE_FONT"] = "1" if mode == "light" else "0"
        if base_font_height is not None:
            env["PERIODIC_BASE_FONT_HEIGHT"] = str(base_font_height)
        else:
            env.pop("PERIODIC_BASE_FONT_HEIGHT", None)
        run(mode, [binary] + options)
        if mode == "light":
            m = re.search(r"^BASE_FONT_HEIGHT=(\d+)$", (out / "light.log").read_text(), re.M)
            if not m:
                raise RuntimeError("light mode did not emit BASE_FONT_HEIGHT")
            base_font_height = int(m.group(1))
            receipt["base_font_height"] = base_font_height
    for key in ("PERIODIC_EXPECT", "PERIODIC_EXPECT_PROFILE", "PERIODIC_EXPECT_DENSITY",
                "PERIODIC_EXPECT_SCALE", "PERIODIC_EXPECT_LARGE_FONT",
                "PERIODIC_PRINT_BASE_FONT", "PERIODIC_BASE_FONT_HEIGHT"):
        env.pop(key, None)
    run("missing-uid", [binary], expect=1, directory=out)
    run("invalid-profile", [binary, "--appearance", "unknown"], expect=1)
    run("missing-option-value", [binary, "--density"], expect=1)
    run("conflicting-modes", [binary, "--historical-resources", "--appearance", "modern-dark"], expect=1)
    run("help", [binary, "--help"])
    receipt["success"] = True
finally:
    if server is not None:
        server.terminate()
        try: server.wait(timeout=5)
        except subprocess.TimeoutExpired: server.kill(); server.wait()
    os.close(read_fd)
    if write_fd >= 0: os.close(write_fd)
    receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
