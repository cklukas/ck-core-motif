#!/usr/bin/env python3
"""Compile and run the installed-prefix WP-14 UI-thread completion suite on Xvfb."""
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
             command: list[str], timeout: int = 180) -> str:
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
    text = log.read_text(errors="replace")
    if process.returncode:
        print(text, end="")
        raise SystemExit(process.returncode)
    return text


def run_with_xvfb(output: Path, env: dict[str, str], receipt: dict,
                  binary: Path) -> str:
    xvfb_run = shutil.which("xvfb-run")
    if xvfb_run:
        return run_step(output, env, receipt, "run",
                        [xvfb_run, "-a", "-s", "-screen 0 1024x768x24", str(binary)])

    xvfb = shutil.which("Xvfb") or ("/opt/X11/bin/Xvfb" if Path("/opt/X11/bin/Xvfb").is_file() else None)
    if not xvfb:
        raise RuntimeError("neither xvfb-run nor Xvfb is available")

    xvfb_log = output / "xvfb.log"
    r_fd, w_fd = os.pipe()
    if platform.system() == "Darwin":
        cmd = [xvfb, "-displayfd", str(w_fd), "-nolock", "-noreset",
               "-screen", "0", "1024x768x24",
               "-listen", "tcp", "-nolisten", "unix", "-nolisten", "local"]
    else:
        cmd = [xvfb, "-displayfd", str(w_fd), "-screen", "0", "1024x768x24",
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
        try:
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
        finally:
            os.close(r_fd)
        disp_num = b"".join(chunks).decode("ascii", errors="replace").strip()
        if not disp_num.isdigit():
            raise RuntimeError(f"Xvfb did not report a display number: {disp_num!r}")
        disp = f"127.0.0.1:{disp_num}" if platform.system() == "Darwin" else f":{disp_num}"
        run_env = dict(env, DISPLAY=disp)
        return run_step(output, run_env, receipt, "run", [str(binary)])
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
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"))
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    output = args.out.resolve()
    if output == prefix or output.is_relative_to(prefix) or prefix.is_relative_to(output):
        parser.error("--out must be separate from --prefix")
    if output.exists():
        shutil.rmtree(output)
    output.mkdir(parents=True)
    (output / "tmp").mkdir()

    libxm = find_library(prefix)
    source = Path(__file__).resolve().parent / "check-ui-completion.c"
    binary = output / "check-ui-completion"
    cxx_source = output / "check-ui-completion-cxx.cpp"
    cxx_obj = output / "check-ui-completion-cxx.o"
    nonthread_source = output / "check-nonthreaded-client.c"
    nonthread_bin = output / "check-nonthreaded-client"

    locale_name = "C" if platform.system() == "Darwin" else "C.UTF-8"
    env = dict(os.environ, TMPDIR=str(output / "tmp"), LC_ALL=locale_name,
               PYTHONDONTWRITEBYTECODE="1")
    for key in ("DISPLAY", "LD_PRELOAD", "LD_AUDIT"):
        env.pop(key, None)
    if platform.system() == "Darwin":
        env["DYLD_LIBRARY_PATH"] = str(prefix / "lib")
    else:
        env["LD_LIBRARY_PATH"] = str(prefix / "lib")

    receipt: dict = {
        "source": str(source),
        "source_sha256": sha256(source),
        "prefix": str(prefix),
        "libXm": str(libxm),
        "output": str(output),
        "steps": [],
        "success": False,
    }
    started = time.monotonic()

    try:
        x_inc: list[str] = []
        x_lib: list[str] = []
        if platform.system() == "Darwin":
            for inc in ("/opt/X11/include", "/opt/homebrew/include"):
                if Path(inc).is_dir():
                    x_inc.append(f"-I{inc}")
            for lib in ("/opt/X11/lib", "/opt/homebrew/lib"):
                if Path(lib).is_dir():
                    x_lib.append(f"-L{lib}")

        cc_cmd = shlex.split(args.cc)
        compile_cmd = [
            *cc_cmd, "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-g",
            "-pthread", f"-I{prefix / 'include'}", *x_inc,
            str(source), f"-L{prefix / 'lib'}", f"-Wl,-rpath,{prefix / 'lib'}",
            *x_lib, "-lXm", "-lXt", "-lX11", "-o", str(binary),
        ]
        run_step(output, env, receipt, "compile", compile_cmd)

        # Verify strict C++20 header compatibility of <Xm/Completion.h> and <Xm/XmAll.h>.
        cxx_source.write_text(
            "#include <Xm/Completion.h>\n"
            "#include <Xm/XmAll.h>\n"
            "int main() { return XmCompletionChannelIsClosed(nullptr) ? 0 : 1; }\n",
            encoding="utf-8",
        )
        cxx_cmd = shlex.split(args.cxx)
        run_step(output, env, receipt, "cxx20-header", [
            *cxx_cmd, "-std=c++20", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
            f"-I{prefix / 'include'}", *x_inc, "-c", str(cxx_source), "-o", str(cxx_obj),
        ])

        # Verify a normal single-threaded Motif client links cleanly without -pthread.
        nonthread_source.write_text(
            "#include <Xm/Xm.h>\n"
            "#include <Xm/PushB.h>\n"
            "int main(void) { return xmPushButtonWidgetClass != NULL ? 0 : 1; }\n",
            encoding="utf-8",
        )
        run_step(output, env, receipt, "nonthreaded-link", [
            *cc_cmd, "-std=c11", "-Wall", "-Wextra", "-Werror",
            f"-I{prefix / 'include'}", *x_inc, str(nonthread_source),
            f"-L{prefix / 'lib'}", f"-Wl,-rpath,{prefix / 'lib'}", *x_lib,
            "-lXm", "-lXt", "-lX11", "-o", str(nonthread_bin),
        ])

        if platform.system() == "Darwin":
            linked = run_step(output, env, receipt, "link", ["otool", "-L", str(binary)])
            matched_libxm = False
            for line in linked.splitlines()[1:]:
                entry = line.strip().split(" ", 1)[0]
                if "libXm." not in entry:
                    continue
                if str(prefix / "lib") in entry:
                    matched_libxm = True
                    break
                if entry.startswith("/") and Path(entry).exists() and Path(entry).resolve(strict=True) == libxm:
                    matched_libxm = True
                    break
            if not matched_libxm:
                raise RuntimeError("binary did not link libXm from selected prefix")
        else:
            linked = run_step(output, env, receipt, "link", ["ldd", str(binary)])
            if str(prefix / "lib/libXm.so.9") not in linked:
                raise RuntimeError("binary did not resolve libXm.so.9 from selected prefix")

        run_log = run_with_xvfb(output, env, receipt, binary)
        if "PASS WP-14 UI-thread completion API" not in run_log:
            raise RuntimeError("WP-14 fixture did not report PASS")

        receipt["output_sha256"] = sha256(output / "run.log")
        receipt["success"] = True
    finally:
        receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        receipt["seconds"] = round(time.monotonic() - started, 3)
        (output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")

    print("PASS WP-14 UI-thread completion API")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
