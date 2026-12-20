#!/usr/bin/env python3
"""Run WP-07 headless AT-SPI D-Bus and Orca/eSpeak-NG native controls journey."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import sys
import tempfile


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()

    if platform.system() != "Linux":
        print("SKIP WP-07 Orca/eSpeak journey requires Linux/Xvfb")
        return 77

    missing = [tool for tool in ("xvfb-run", "Xvfb", "dbus-run-session", "gdbus",
                                 "openbox", "xdotool", "orca", "speech-dispatcher",
                                 "espeak-ng", "pkg-config")
               if not shutil.which(tool)]
    if missing:
        print("SKIP WP-07 Orca/eSpeak journey missing runtime tools:", ", ".join(missing))
        return 77
    if not any(Path(p).is_file() for p in (
        "/usr/lib/speech-dispatcher-modules/sd_espeak-ng",
        "/usr/libexec/speech-dispatcher-modules/sd_espeak-ng",
    )):
        print("SKIP WP-07 Orca/eSpeak journey missing speech-dispatcher-espeak-ng")
        return 77
    gi_check = subprocess.run(
        [sys.executable, "-c",
         "import gi; gi.require_version('Gio', '2.0'); from gi.repository import Gio, GLib"],
        capture_output=True, text=True,
    )
    if gi_check.returncode != 0:
        print("SKIP WP-07 Orca/eSpeak journey missing Python GI Gio bindings")
        return 77

    root = Path(__file__).resolve().parents[2]
    prefix = args.prefix.resolve(strict=True)
    out = args.out.resolve()
    if out.exists():
        parser.error("--out must be a fresh directory")
    out.mkdir(parents=True)

    cc = os.environ.get("CC", "cc")
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "xft", "fontconfig"], text=True
    ))
    fixture_bin = out / "native-controls"
    compile_cmd = [
        cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
        "-D_POSIX_C_SOURCE=200809L",
        "-I" + str(prefix / "include"),
        str(root / "tests/accessibility/native_controls.c"),
        "-L" + str(prefix / "lib"),
        "-Wl,-rpath," + str(prefix / "lib"),
        "-lXm", "-lXt", "-lX11", *flags,
        "-o", str(fixture_bin),
    ]
    subprocess.run(compile_cmd, check=True)

    # observe_orca.py enforces UNIX socket path limits (runtime <= 60 bytes,
    # out/spd.sock <= 100 bytes). Choose the shortest writable directory so
    # both deeply nested local test paths and CI RUNNER_TEMP stay in bounds.
    candidates = []
    if os.environ.get("TMPDIR"):
        candidates.append(Path(os.environ["TMPDIR"]).resolve())
    candidates.extend([out, Path.home() / "tmp", Path("/tmp")])
    rt_parent = next(
        (p for p in candidates if p.is_dir() and len(os.fsencode(p)) + 12 <= 60),
        Path("/tmp"),
    )
    out_parent = next(
        (p for p in candidates if p.is_dir() and len(os.fsencode(p)) + 24 <= 100),
        Path("/tmp"),
    )
    orca_out = out / "orca"
    if len(os.fsencode(orca_out / "spd.sock")) > 100:
        orca_out = Path(tempfile.mkdtemp(prefix="o-", dir=str(out_parent)))
        orca_out.rmdir()
    rt_dir = Path(tempfile.mkdtemp(prefix="r-", dir=str(rt_parent)))
    rt_dir.rmdir()

    try:
        res = subprocess.run([
            sys.executable,
            str(root / "tests/accessibility/observe_orca.py"),
            "--fixture", str(fixture_bin),
            "--prefix", str(prefix),
            "--out", str(orca_out),
            "--runtime", str(rt_dir),
        ], cwd=root)
        if orca_out != out / "orca" and orca_out.exists():
            receipt = orca_out / "receipt.json"
            if receipt.is_file():
                shutil.copy2(receipt, out / "receipt.json")
            if res.returncode != 0:
                diag_dir = out / "orca-logs"
                diag_dir.mkdir(exist_ok=True)
                for pattern in ("orca.debug", "*.stderr", "*.stdout", "*.log"):
                    for item in orca_out.glob(pattern):
                        if item.is_file():
                            shutil.copy2(item, diag_dir / item.name)
                if (orca_out / "logs").is_dir():
                    shutil.copytree(orca_out / "logs", diag_dir / "speechd-logs",
                                    dirs_exist_ok=True)
            shutil.rmtree(orca_out, ignore_errors=True)
        return res.returncode
    finally:
        shutil.rmtree(rt_dir, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
