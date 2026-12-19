#!/usr/bin/env python3
"""Run WP-06 headless local Compose/dead-key and standalone combining-mark IME tests."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()

    if platform.system() != "Linux":
        print("SKIP WP-06 local Compose requires Linux/Xvfb")
        return 77

    missing = [tool for tool in ("Xvfb", "openbox", "xdotool", "xdpyinfo", "xprop", "pkg-config")
               if not shutil.which(tool)]
    if missing:
        print("SKIP WP-06 local Compose missing runtime tools:", ", ".join(missing))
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
        "--only", "local-compose",
    ]
    res = subprocess.run(cmd, cwd=root)
    return res.returncode


if __name__ == "__main__":
    raise SystemExit(main())
