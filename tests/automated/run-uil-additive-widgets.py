#!/usr/bin/env python3
"""Compile additive-widgets.uil via installed uil and fetch all 47 additive
UIL widget/layout classes through Mrm on Xvfb."""
from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import select
import shlex
import shutil
import signal
import subprocess
import time


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def find_library(prefix: Path, stem: str) -> Path:
    lib_dir = prefix / "lib"
    for suffix in (".so", ".dylib"):
        candidate = lib_dir / f"{stem}{suffix}"
        if candidate.exists():
            return candidate.resolve(strict=True)
    raise FileNotFoundError(f"no {stem} shared library under {lib_dir}")


def run_step(output: Path, env: dict[str, str], receipt: dict, name: str,
             command: list[str], timeout: int = 180) -> None:
    log = output / f"{name}.log"
    began = time.monotonic()
    with log.open("w") as stream:
        process = subprocess.Popen(command, cwd=output, env=env, stdout=stream,
                                   stderr=subprocess.STDOUT, start_new_session=True)
        try:
            process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGTERM)
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
            receipt["steps"].append({"name": name, "exit": 124,
                                     "seconds": round(time.monotonic() - began, 3),
                                     "log": str(log)})
            raise RuntimeError(f"{name} exceeded its {timeout}-second timeout")
    receipt["steps"].append({"name": name, "command": [str(item) for item in command],
                             "exit": process.returncode,
                             "seconds": round(time.monotonic() - began, 3),
                             "log": str(log)})
    if process.returncode:
        print(log.read_text(errors="replace"), end="")
        raise SystemExit(process.returncode)


def run_with_xvfb(output: Path, env: dict[str, str], receipt: dict,
                  name: str, command: list[str]) -> None:
    xvfb_run = shutil.which("xvfb-run")
    if xvfb_run:
        run_step(output, env, receipt, name,
                 [xvfb_run, "-a", "-s", "-screen 0 1280x960x24", *command])
        return

    xvfb = shutil.which("Xvfb") or ("/opt/X11/bin/Xvfb" if Path("/opt/X11/bin/Xvfb").is_file() else None)
    if not xvfb:
        raise RuntimeError("neither xvfb-run nor Xvfb is available")

    xvfb_log = output / f"{name}-xvfb.log"
    r_fd, w_fd = os.pipe()
    if platform.system() == "Darwin":
        cmd = [xvfb, "-displayfd", str(w_fd), "-nolock", "-noreset",
               "-screen", "0", "1280x960x24",
               "-listen", "tcp", "-nolisten", "unix", "-nolisten", "local"]
    else:
        cmd = [xvfb, "-displayfd", str(w_fd), "-screen", "0", "1280x960x24",
               "-nolisten", "tcp"]
    with xvfb_log.open("w") as err_stream:
        server = subprocess.Popen(
            cmd, stdout=err_stream, stderr=subprocess.STDOUT,
            pass_fds=(w_fd,), start_new_session=True,
        )
    os.close(w_fd)
    try:
        chunks = []
        deadline = time.monotonic() + 15.0
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                break
            ready, _, _ = select.select([r_fd], [], [], remaining)
            if not ready:
                break
            data = os.read(r_fd, 64)
            if not data:
                break
            chunks.append(data)
            if b"\n" in data:
                break
        os.close(r_fd)
        disp_num = b"".join(chunks).decode("ascii", errors="replace").strip()
        if not disp_num.isdigit():
            raise RuntimeError(f"Xvfb did not report a display number: {disp_num!r}")
        disp = f"127.0.0.1:{disp_num}" if platform.system() == "Darwin" else f":{disp_num}"
        run_env = dict(env, DISPLAY=disp)
        run_step(output, run_env, receipt, name, command)
    finally:
        if server.poll() is None:
            server.terminate()
            try:
                server.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--wmd", type=Path, default=None,
                        help="optional external motif.wmd to also verify")
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    output = args.out.resolve()
    if output.exists() or output.is_relative_to(prefix) or prefix.is_relative_to(output):
        parser.error("--out must be fresh and separate from --prefix")
    output.mkdir(parents=True)
    (output / "tmp").mkdir()

    uil_bin = prefix / "bin" / "uil"
    if not uil_bin.is_file():
        raise FileNotFoundError(f"missing installed uil compiler at {uil_bin}")
    uil_source = Path(__file__).with_name("additive-widgets.uil").resolve()
    c_source = Path(__file__).with_name("check-uil-additive-widgets.c").resolve()
    uid_builtin = output / "additive-widgets.uid"
    binary = output / "check-uil-additive-widgets"
    xm_lib = find_library(prefix, "libXm")
    mrm_lib = find_library(prefix, "libMrm")

    system = platform.system()
    env = dict(os.environ, TMPDIR=str(output / "tmp"), LC_ALL="C",
               PYTHONDONTWRITEBYTECODE="1")
    env.pop("DISPLAY", None)
    if system == "Darwin":
        env["DYLD_LIBRARY_PATH"] = str(prefix / "lib")
    else:
        env["LD_LIBRARY_PATH"] = str(prefix / "lib")

    receipt = {
        "xm_library": str(xm_lib),
        "xm_sha256": sha256(xm_lib),
        "mrm_library": str(mrm_lib),
        "mrm_sha256": sha256(mrm_lib),
        "uil_source": str(uil_source),
        "c_source": str(c_source),
        "prefix": str(prefix),
        "output": str(output),
        "platform": system,
        "architecture": platform.machine(),
        "steps": [],
        "success": False,
    }
    started = time.monotonic()

    try:
        run_step(output, env, receipt, "uil-compile-builtin",
                 [str(uil_bin), "-o", str(uid_builtin), str(uil_source)])
        if not uid_builtin.is_file() or uid_builtin.stat().st_size == 0:
            raise RuntimeError("uil did not emit additive-widgets.uid")

        cc_cmd = shlex.split(os.environ.get("CC", "cc"))
        flags = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-g",
                 "-I" + str(prefix / "include"),
                 "-L" + str(prefix / "lib"),
                 "-Wl,-rpath," + str(prefix / "lib")]
        if system == "Darwin":
            for inc in ("/opt/X11/include", "/opt/homebrew/include"):
                if Path(inc).is_dir():
                    flags.append("-I" + inc)
            for lib in ("/opt/X11/lib", "/opt/homebrew/lib"):
                if Path(lib).is_dir():
                    flags.append("-L" + lib)
        run_step(output, env, receipt, "compile",
                 [*cc_cmd, *flags, str(c_source), "-lMrm", "-lXm", "-lXt", "-lX11",
                  "-o", str(binary)])

        run_with_xvfb(output, env, receipt, "run-builtin", [str(binary), str(uid_builtin)])
        if "PASS uil-additive-widgets:" not in (output / "run-builtin.log").read_text():
            raise RuntimeError("regression did not report pass marker (builtin)")

        if args.wmd is not None:
            wmd = args.wmd.resolve(strict=True)
            uid_wmd = output / "additive-widgets-wmd.uid"
            run_step(output, env, receipt, "uil-compile-wmd",
                     [str(uil_bin), "-wmd", str(wmd), "-o", str(uid_wmd), str(uil_source)])
            run_with_xvfb(output, env, receipt, "run-wmd", [str(binary), str(uid_wmd)])
            if "PASS uil-additive-widgets:" not in (output / "run-wmd.log").read_text():
                raise RuntimeError("regression did not report pass marker (wmd)")

        receipt["success"] = True
    finally:
        receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        receipt["seconds"] = round(time.monotonic() - started, 3)
        (output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")

    print((output / "run-builtin.log").read_text().strip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
