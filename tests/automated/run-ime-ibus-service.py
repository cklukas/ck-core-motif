#!/usr/bin/env python3
"""Run WP-06 headless IBus/m17n XIM commit/cancel/restart/loss and combining-mark tests."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


def has_ibus_gi() -> bool:
    check = subprocess.run(
        [sys.executable, "-c",
         "import gi; gi.require_version('IBus', '1.0'); from gi.repository import Gio, GLib, IBus"],
        capture_output=True, text=True,
    )
    return check.returncode == 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()

    if platform.system() != "Linux":
        print("SKIP WP-06 IBus/m17n XIM requires Linux/Xvfb")
        return 77

    missing = [tool for tool in ("xvfb-run", "Xvfb", "xauth", "dbus-run-session",
                                 "ibus", "ibus-daemon", "xdotool", "xprop", "pkg-config")
               if not shutil.which(tool)]
    if missing:
        print("SKIP WP-06 IBus/m17n XIM missing runtime tools:", ", ".join(missing))
        return 77
    for req in ("/usr/share/m17n/vi-telex.mim", "/usr/share/m17n/hi-itrans.mim",
                "/usr/share/m17n/unicode.mim", "/usr/share/ibus/component/m17n.xml"):
        if not Path(req).is_file():
            print(f"SKIP WP-06 IBus/m17n XIM missing {req}")
            return 77
    if not has_ibus_gi():
        print("SKIP WP-06 IBus/m17n XIM missing Python GI IBus bindings")
        return 77

    root = Path(__file__).resolve().parents[2]
    prefix = args.prefix.resolve(strict=True)
    out = args.out.resolve()
    cc = os.environ.get("CC", "cc")
    cmd = [
        sys.executable,
        str(root / "tests/automated/check-native-features.py"),
        "--prefix", str(prefix),
        "--out", str(out),
        "--cc", cc,
        "--only", "xim-service",
    ]
    res = subprocess.run(cmd, cwd=root)
    return res.returncode


if __name__ == "__main__":
    raise SystemExit(main())
