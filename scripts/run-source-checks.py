#!/usr/bin/env python3
"""Run every zero-argument tests/automated/check-*.py source-contract guard."""
from __future__ import annotations
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]

# Scripts under tests/automated/check-*.py that require explicit runtime/build
# arguments and are exercised by dedicated workflows rather than the zero-arg
# source-contract sweep.
PARAMETERIZED_CHECKS = frozenset({
    "check-docs-provenance.py",
    "check-modern-c-generator.py",
    "check-native-features.py",
    "check-prompt-geometry.py",
    "check-symbol-aliases.py",
})


def run_check(script: Path, timeout: int) -> tuple[str, str, str]:
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")
    try:
        result = subprocess.run(
            [sys.executable, str(script)],
            cwd=ROOT,
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=timeout,
        )
    except subprocess.TimeoutExpired as exc:
        out = exc.stdout or ""
        if isinstance(out, bytes):
            out = out.decode(errors="replace")
        return (script.name, "timeout", out)
    if result.returncode == 0:
        return (script.name, "pass", "")
    return (script.name, f"exit{result.returncode}", result.stdout)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--jobs",
        type=int,
        default=min(6, os.cpu_count() or 1),
        help="parallel worker count (default: min(6, cpu_count))",
    )
    parser.add_argument(
        "--timeout",
        type=int,
        default=60,
        help="per-script timeout in seconds (default: 60)",
    )
    args = parser.parse_args()
    jobs = max(1, min(args.jobs, 6))

    all_checks = sorted((ROOT / "tests/automated").glob("check-*.py"))
    all_names = {p.name for p in all_checks}
    stale = sorted(PARAMETERIZED_CHECKS - all_names)
    if stale:
        print(f"ERROR stale PARAMETERIZED_CHECKS entries: {stale}", file=sys.stderr)
        return 2

    to_run = [p for p in all_checks if p.name not in PARAMETERIZED_CHECKS]
    started = time.monotonic()
    passed = 0
    failed: list[tuple[str, str, str]] = []

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for name, status, output in pool.map(
            lambda p: run_check(p, args.timeout), to_run
        ):
            if status == "pass":
                passed += 1
            else:
                failed.append((name, status, output))

    elapsed = time.monotonic() - started
    print(
        f"source-checks: {passed} passed, {len(failed)} failed, "
        f"{len(PARAMETERIZED_CHECKS)} parameterized-skipped in {elapsed:.1f}s"
    )
    for name, status, output in failed:
        print(f"\nFAIL {name} ({status}):")
        print(output.rstrip())
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
