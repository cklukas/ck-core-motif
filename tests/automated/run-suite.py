#!/usr/bin/env python3
"""Run every run-*.py test of this tree against an installed toolkit prefix.

    run-suite.py PREFIX OUTDIR [--build-dir BUILD] [--only NAME ...] [--timeout SECONDS] [--resume]

This is the driver of the continuous-integration job (docs/ci.md) and of the
hardening lane: it runs the headless regression tests of tests/automated one
at a time against a prefix that holds an installed build (make install of
bindings, bitmaps, config, localized, lib, include, tools/wml, clients/xmbind,
clients/uil and clients/mwm), so the tests exercise the installed headers,
libraries and tools.  When --build-dir BUILD is also supplied, tests that
additionally require a configured build tree (for example Periodic UIL or
gallery-object regressions) are included too.

Scripts that need other required inputs (a gallery binary, a display, macOS,
or destructive build-tree mutations) are listed as skipped; they are not
failures, but the summary names how many there were.  The scripts start their
own X server, so the driver removes DISPLAY from their environment and exports
MOTIF_TEST_PREFIX=PREFIX.  This file is not run itself.

Writes OUTDIR/summary.tsv (name, status, seconds) and one log OUTDIR/NAME.log
per script.  The exit status is 1 when any script that ran did not pass
(status exitN or timeout), 2 for a usage error, else 0.
"""
import argparse
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]

# Scripts handled by dedicated workflows/tools or requiring platform-specific
# or destructive setups that do not belong in the generic installed-prefix loop.
EXCLUDED_SCRIPTS = frozenset({
    "run-animate-speed.py",
    "run-font-selector-modern.py",
    "run-gallery-demo-reflow.py",
    "run-gallery-dialog-shell.py",
    "run-gallery-installed-demos.py",
    "run-gallery-integration.py",
    "run-gallery-pages.py",
    "run-gallery-screenshot-matrix.py",
    "run-gallery-screenshots.py",
    "run-gallery-window-geometry.py",
    "run-modern-macos-audit.py",
})

# Scripts that expect an existing DISPLAY instead of starting Xvfb themselves.
NEEDS_XVFB_SCRIPTS = frozenset({
    "run-buffered-paint.py",
    "run-paint-window-attributes.py",
})


def command_line(script, prefix, out, build_dir=None):
    """The argument list for SCRIPT, or None when it needs inputs this driver cannot supply."""
    if script.name in EXCLUDED_SCRIPTS:
        return None
    name = script.stem[4:]
    if script.name == "run-uil-zero-topmost.py":
        uil = prefix / "bin" / "uil"
        if not uil.is_file():
            return None
        module = out / "uil-zero-topmost-input.uil"
        return [str(uil), str(module), str(out / name / "zero_topmost.uid")]
    if script.name in NEEDS_XVFB_SCRIPTS:
        if build_dir is None or shutil.which("xvfb-run") is None:
            return None
        if script.name == "run-paint-window-attributes.py" and platform.system() != "Linux":
            return None
        return ["--build", str(build_dir), "--out", str(out / name)]
    text = script.read_text()
    adds = re.findall(r"add_argument\(\s*[\"']([^\"']+)[\"']([^)]*)\)", text)
    positional = [a for a, rest in adds if not a.startswith("-") and "nargs" not in rest]
    required = [a for a, rest in adds if a.startswith("-") and "required=True" in rest]
    flags = {a for a, _ in adds}
    usage = re.search(r"usage: run-[a-z0-9-]+\.py ([A-Z_ ]+)[\"']", text)
    if positional == ["prefix", "results"] and not required:
        return [str(prefix), str(out / name)]
    if positional == ["results"] and not required:
        return [str(out / name)]
    if not positional and {"--prefix", "--out"} <= flags and set(required) <= {"--prefix", "--out"}:
        return ["--prefix", str(prefix), "--out", str(out / name)]
    if not positional and set(required) == {"--out"}:
        return ["--out", str(out / name)]
    if not positional and set(required) == {"--uil"}:
        uil = prefix / "bin" / "uil"
        return ["--uil", str(uil)] if uil.is_file() else None
    if not adds and usage and usage.group(1).split() in (["PREFIX", "RESULTS"], ["PREFIX", "OUTPUT_DIR"]):
        return [str(prefix), str(out / name)]
    if not adds and "from sanitized_sources import Session" in text:
        return None
    if not adds and "MOTIF_TEST_PREFIX" in text:
        if usage and usage.group(1).split() == ["PREFIX"]:
            return [str(prefix)]
        return []
    if not adds and "argparse" not in text and "sys.argv" not in text:
        return []
    if build_dir is not None:
        if not positional and set(required) == {"--prefix", "--build-dir", "--out"}:
            return ["--prefix", str(prefix), "--build-dir", str(build_dir), "--out", str(out / name)]
        if not positional and set(required) == {"--build", "--out"}:
            if name.startswith("periodic-") and not (build_dir / "demos/programs/periodic/periodic.uid").is_file():
                return None
            return ["--build", str(build_dir), "--out", str(out / name)]
        if not positional and set(required) == {"--build", "--results"}:
            if "gallery_examples.o" in text and not (build_dir / "demos/programs/ckmotif-gallery/gallery_examples.o").is_file():
                return None
            argv = ["--build", str(build_dir), "--results", str(out / name)]
            if "--cc" in flags and os.environ.get("CC"):
                argv.extend(["--cc", os.environ["CC"]])
            return argv
        if not positional and set(required) == {"--build-root", "--out"}:
            if name == "mwm-workspace-integration" and not (build_dir / "demos/programs/workspace/.libs/wsm").is_file():
                return None
            return ["--build-root", str(build_dir), "--out", str(out / name)]
        if positional == ["wmluiltok", "results"] and not required:
            wmluiltok = build_dir / "tools/wml/wmluiltok"
            return [str(wmluiltok), str(out / name)] if wmluiltok.is_file() else None
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("prefix", type=Path, help="installed toolkit prefix")
    ap.add_argument("out", type=Path, help="absolute results directory (summary.tsv and the logs go here)")
    ap.add_argument("--build-dir", type=Path, default=None,
                    help="optional configured build tree to enable build-tree and Periodic tests")
    ap.add_argument("--only", nargs="*", metavar="NAME", help="run only these tests (the NAME of run-NAME.py)")
    ap.add_argument("--timeout", type=int, default=900, help="seconds per script (default 900)")
    ap.add_argument("--resume", action="store_true",
                    help="skip scripts that already have a result other than 'skipped' in summary.tsv")
    args = ap.parse_args()
    prefix, out = args.prefix.resolve(), args.out.resolve()
    build_dir = args.build_dir.resolve() if args.build_dir is not None else None
    if not (prefix / "lib").is_dir():
        ap.error(f"{prefix} is not an installed prefix (no lib directory)")
    if build_dir is not None and not build_dir.is_dir():
        ap.error(f"{build_dir} is not a build directory")
    out.mkdir(parents=True, exist_ok=True)
    summary_path = out / "summary.tsv"
    done = set()
    if args.resume and summary_path.exists():
        done = {line.split("\t")[0] for line in summary_path.read_text().splitlines()
                if line.split("\t")[1] != "skipped"}
    counts = {"pass": 0, "skipped": 0, "failed": 0}
    failed = []
    with open(summary_path, "a") as summary:
        for script in sorted((ROOT / "tests/automated").glob("run-*.py")):
            name = script.stem[4:]
            if script.name == Path(__file__).name or name in done or (args.only and name not in args.only):
                continue
            argv = command_line(script, prefix, out, build_dir=build_dir)
            if argv is None:
                summary.write(f"{name}\tskipped\t0\n")
                summary.flush()
                counts["skipped"] += 1
                continue
            env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", MOTIF_TEST_PREFIX=str(prefix))
            env.pop("DISPLAY", None)
            started = time.time()
            if script.name == "run-uil-zero-topmost.py":
                module = out / "uil-zero-topmost-input.uil"
                if not module.exists():
                    module.write_text(
                        'module zero_topmost\nvalue\n    exported_literal : exported "ok";\nend module;\n',
                        encoding="utf-8",
                    )
            cmd = [sys.executable, str(script), *argv]
            if script.name in NEEDS_XVFB_SCRIPTS:
                cmd = ["xvfb-run", "-a", *cmd]
            try:
                result = subprocess.run(cmd, cwd=ROOT, env=env,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                        timeout=args.timeout)
                if result.returncode == 0:
                    status = "pass"
                elif result.returncode == 77:
                    status = "skipped"
                else:
                    status = f"exit{result.returncode}"
                log = result.stdout
            except subprocess.TimeoutExpired as expired:
                status, log = "timeout", expired.stdout or ""
                if isinstance(log, bytes):
                    log = log.decode(errors="replace")
            (out / f"{name}.log").write_text(log)
            summary.write(f"{name}\t{status}\t{time.time() - started:.1f}\n")
            summary.flush()
            print(f"{status:8} {name}", flush=True)
            if status == "pass":
                counts["pass"] += 1
            elif status == "skipped":
                counts["skipped"] += 1
            else:
                counts["failed"] += 1
                failed.append(name)
    print(f"{counts['pass']} passed, {counts['failed']} failed, {counts['skipped']} skipped "
          f"(they need inputs this driver does not supply)")
    if failed:
        print("failed: " + " ".join(failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
