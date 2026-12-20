#!/usr/bin/env python3
"""Build and run the installed-prefix XmToolbar contract probe on Xvfb."""
import os
from pathlib import Path
import platform
import select
import shlex
import shutil
import subprocess
import sys
import time


def run_with_xvfb(binary: Path, env: dict[str, str], log_dir: Path) -> None:
    xvfb_run = shutil.which("xvfb-run")
    if xvfb_run:
        subprocess.run([xvfb_run, "-a", str(binary)], check=True, env=env)
        return
    xvfb = shutil.which("Xvfb") or ("/opt/X11/bin/Xvfb" if Path("/opt/X11/bin/Xvfb").is_file() else None)
    if not xvfb:
        raise RuntimeError("neither xvfb-run nor Xvfb is available")
    r_fd, w_fd = os.pipe()
    cmd = ([xvfb, "-displayfd", str(w_fd), "-nolock", "-noreset", "-screen", "0",
            "1280x960x24", "-listen", "tcp", "-nolisten", "unix", "-nolisten", "local"]
           if platform.system() == "Darwin"
           else [xvfb, "-displayfd", str(w_fd), "-screen", "0", "1280x960x24", "-nolisten", "tcp"])
    with (log_dir / "xvfb.log").open("w") as err_stream:
        server = subprocess.Popen(cmd, stdout=err_stream, stderr=subprocess.STDOUT,
                                  pass_fds=(w_fd,), start_new_session=True)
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
        subprocess.run([str(binary)], check=True, env=dict(env, DISPLAY=disp))
    finally:
        if server.poll() is None:
            server.terminate()
            try:
                server.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()


def main():
    prefix = Path(os.environ.get("MOTIF_TEST_PREFIX", ""))
    if not prefix.is_absolute():
        raise SystemExit("MOTIF_TEST_PREFIX must be an absolute installed prefix")
    root = Path(__file__).resolve().parents[2]
    temp = prefix / "tmp-toolbar"
    temp.mkdir(parents=True, exist_ok=True)
    binary = temp / "check-toolbar"
    system = platform.system()
    env = dict(os.environ, TMPDIR=str(temp), LC_ALL="C" if system == "Darwin" else "C.UTF-8")
    env.pop("DISPLAY", None)
    env["DYLD_LIBRARY_PATH" if system == "Darwin" else "LD_LIBRARY_PATH"] = str(prefix / "lib")
    cc_cmd = shlex.split(os.environ.get("CC", "cc"))
    flags = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-g", "-O2",
             "-I" + str(prefix / "include"), "-L" + str(prefix / "lib"),
             "-Wl,-rpath," + str(prefix / "lib")]
    if system == "Darwin":
        for inc in ("/opt/X11/include", "/opt/homebrew/include"):
            if Path(inc).is_dir():
                flags.append("-I" + inc)
        for lib in ("/opt/X11/lib", "/opt/homebrew/lib"):
            if Path(lib).is_dir():
                flags.append("-L" + lib)
    subprocess.run([*cc_cmd, *flags, str(root / "tests/automated/check-toolbar.c"),
                    "-lXm", "-lXt", "-lX11", "-o", str(binary)],
                   check=True, env=env)
    run_with_xvfb(binary, env, temp)


if __name__ == "__main__":
    sys.exit(main())
