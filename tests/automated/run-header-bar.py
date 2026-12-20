#!/usr/bin/env python3
"""Compile and run the installed-prefix XmHeaderBar regression suite on Xvfb."""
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


def find_library(prefix: Path) -> Path:
    lib_dir = prefix / "lib"
    for name in ("libXm.so", "libXm.dylib"):
        candidate = lib_dir / name
        if candidate.exists():
            return candidate.resolve(strict=True)
    raise FileNotFoundError(f"no libXm shared library under {lib_dir}")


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
                  binary: Path) -> None:
    xvfb_run = shutil.which("xvfb-run")
    if xvfb_run:
        run_step(output, env, receipt, "run",
                 [xvfb_run, "-a", "-s", "-screen 0 1280x960x24", str(binary)])
        return

    xvfb = shutil.which("Xvfb") or ("/opt/X11/bin/Xvfb" if Path("/opt/X11/bin/Xvfb").is_file() else None)
    if not xvfb:
        raise RuntimeError("neither xvfb-run nor Xvfb is available")

    xvfb_log = output / "xvfb.log"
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
        run_step(output, run_env, receipt, "run", [str(binary)])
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
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    output = args.out.resolve()
    if output.exists() or output.is_relative_to(prefix) or prefix.is_relative_to(output):
        parser.error("--out must be fresh and separate from --prefix")
    output.mkdir(parents=True)
    (output / "tmp").mkdir()

    source = Path(__file__).with_name("check-header-bar.c").resolve()
    binary = output / "check-header-bar"
    library = find_library(prefix)
    system = platform.system()
    env = dict(os.environ, TMPDIR=str(output / "tmp"), LC_ALL="C",
               PYTHONDONTWRITEBYTECODE="1")
    env.pop("DISPLAY", None)
    if system == "Darwin":
        env["DYLD_LIBRARY_PATH"] = str(prefix / "lib")
    else:
        env["LD_LIBRARY_PATH"] = str(prefix / "lib")

    receipt = {
        "library": str(library),
        "library_sha256": sha256(library),
        "source": str(source),
        "source_sha256": sha256(source),
        "prefix": str(prefix),
        "output": str(output),
        "platform": system,
        "architecture": platform.machine(),
        "steps": [],
        "success": False,
    }
    started = time.monotonic()

    try:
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
                 [*cc_cmd, *flags, str(source), "-lXm", "-lXt", "-lX11",
                  "-o", str(binary)])
        if system == "Darwin":
            run_step(output, env, receipt, "link", ["otool", "-L", str(binary)])
            link_out = (output / "link.log").read_text()
            if "libXm" not in link_out:
                raise RuntimeError("regression did not link libXm")
        else:
            run_step(output, env, receipt, "link", ["ldd", str(binary)])
            link_out = (output / "link.log").read_text()
            if "libXm.so" not in link_out or str(prefix / "lib") not in link_out:
                raise RuntimeError("regression did not link installed prefix libXm")

        run_with_xvfb(output, env, receipt, binary)
        if "PASS header-bar:" not in (output / "run.log").read_text():
            raise RuntimeError("regression did not report its pass marker")
        if sha256(library) != receipt["library_sha256"]:
            raise RuntimeError("library changed during qualification")
        receipt["success"] = True
    finally:
        receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        receipt["seconds"] = round(time.monotonic() - started, 3)
        (output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")

    print((output / "run.log").read_text().strip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
