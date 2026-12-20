#!/usr/bin/env python3
"""Compile and run the installed-prefix XmSplitLayout regression suite on Xvfb."""
from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import signal
import subprocess
import sys
import time


ATSPI_OBSERVER = r"""
import json
import os
from pathlib import Path
import re
import select
import subprocess
import sys
import time

binary = Path(sys.argv[1]).resolve(strict=True)
results = Path(sys.argv[2]).resolve(strict=True)

def gdbus_call(bus_flag, dest, path, method, *args):
    cmd = ["gdbus", "call", *bus_flag, "--dest", dest,
           "--object-path", path, "--method", method, "--", *map(str, args)]
    res = subprocess.run(cmd, text=True, capture_output=True, timeout=10)
    if res.returncode != 0:
        raise RuntimeError(f"gdbus failed ({cmd}): {res.stderr}")
    return res.stdout

addr_out = gdbus_call(["--session"], "org.a11y.Bus", "/org/a11y/bus",
                      "org.a11y.Bus.GetAddress")
m = re.search(r"\('([^']+)'", addr_out)
assert m, f"Could not parse AT-SPI bus address from {addr_out}"
atspi_addr = m.group(1)
addr_flags = ["--address", atspi_addr]

mon = subprocess.Popen(
    ["dbus-monitor", "--address", atspi_addr,
     "interface='org.a11y.atspi.Event.Object',member='PropertyChange'"],
    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
)
time.sleep(0.1)

proc = subprocess.Popen(
    [str(binary), "--atspi-observer"],
    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
)
try:
    rlist, _, _ = select.select([proc.stdout], [], [], 10.0)
    assert rlist, "Timed out waiting for check-split-layout observer JSON"
    line = proc.stdout.readline()
    assert line, f"Fixture exited early: {proc.stderr.read()}"
    meta = json.loads(line)
    bus_name = meta["bus"]
    div_path = meta["divider_path"]
    assert bus_name and div_path.startswith("/org/a11y/atspi/accessible/"), meta

    def get_div_value():
        raw = gdbus_call(addr_flags, bus_name, div_path,
                         "org.freedesktop.DBus.Properties.Get",
                         "org.a11y.atspi.Value", "CurrentValue")
        vm = re.search(r"([0-9]+(?:\.[0-9]+)?)", raw)
        assert vm, f"Could not parse CurrentValue from {raw}"
        return float(vm.group(1))

    role_raw = gdbus_call(addr_flags, bus_name, div_path,
                          "org.a11y.atspi.Accessible.GetRole")
    assert "uint32 51" in role_raw, f"Expected SLIDER role (51), got {role_raw}"
    val0 = get_div_value()
    assert abs(val0 - 500.0) < 0.5, f"Expected initial 500.0, got {val0}"

    # 1. Interactive keyboard move on divider: 200 -> 220 (ratio 500 -> 550)
    proc.stdin.write("move\n")
    proc.stdin.flush()
    rlist, _, _ = select.select([proc.stdout], [], [], 10.0)
    assert rlist and proc.stdout.readline().strip() == "moved"
    val1 = get_div_value()
    assert abs(val1 - 550.0) < 0.5, f"Expected 550.0 after move, got {val1}"

    # 2. AT-SPI Action.DoAction(0) increment on divider: 220 -> 240 (ratio 550 -> 600)
    act_res = gdbus_call(addr_flags, bus_name, div_path,
                         "org.a11y.atspi.Action.DoAction", 0)
    assert "true" in act_res, act_res
    val2 = get_div_value()
    assert abs(val2 - 600.0) < 0.5, f"Expected 600.0 after DoAction(0), got {val2}"

    # 3. Programmatic XtVaSetValues(XmNsplitRatio, 700)
    proc.stdin.write("setval\n")
    proc.stdin.flush()
    rlist, _, _ = select.select([proc.stdout], [], [], 10.0)
    assert rlist and proc.stdout.readline().strip() == "setval"
    val3 = get_div_value()
    assert abs(val3 - 700.0) < 0.5, f"Expected 700.0 after SetValues, got {val3}"

    # 4. AT-SPI Value.CurrentValue setter on divider: 700 -> 350
    gdbus_call(addr_flags, bus_name, div_path,
               "org.freedesktop.DBus.Properties.Set",
               "org.a11y.atspi.Value", "CurrentValue", "<double 350.0>")
    val4 = get_div_value()
    assert abs(val4 - 350.0) < 0.5, f"Expected 350.0 after Value.Set, got {val4}"

    proc.stdin.write("quit\n")
    proc.stdin.flush()
    rc = proc.wait(timeout=10)
    assert rc == 0, f"Observer fixture exited with rc={rc}: {proc.stderr.read()}"
    proc = None

    time.sleep(0.2)
    mon.terminate()
    mon_out, _ = mon.communicate(timeout=5)
    mon = None
    (results / "atspi-monitor.log").write_text(mon_out)

    # Split dbus-monitor output into per-signal blocks and verify PropertyChange:accessible-value
    # was emitted specifically from divider_path for 550, 600, 700, and 350.
    blocks = re.split(r"(?=^signal )", mon_out, flags=re.MULTILINE)
    div_values = []
    for blk in blocks:
        if f"path={div_path};" not in blk:
            continue
        if "member=PropertyChange" not in blk or '"accessible-value"' not in blk:
            continue
        dm = re.search(r"double\s+([0-9]+(?:\.[0-9]+)?)", blk)
        if dm:
            div_values.append(float(dm.group(1)))

    for expected in (550.0, 600.0, 700.0, 350.0):
        assert any(abs(v - expected) < 0.5 for v in div_values), (
            f"Missing PropertyChange:accessible-value={expected} on {div_path}; "
            f"observed={div_values}\n--- monitor ---\n{mon_out}"
        )
    print(f"PASS split-layout AT-SPI observer ({div_path}, values={div_values})")
finally:
    if proc is not None:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
    if mon is not None:
        mon.terminate()
        try:
            mon.wait(timeout=2)
        except subprocess.TimeoutExpired:
            mon.kill()
"""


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
    cmd = ([xvfb, "-displayfd", str(w_fd), "-nolock", "-noreset", "-screen", "0",
            "1280x960x24", "-listen", "tcp", "-nolisten", "unix", "-nolisten", "local"]
           if platform.system() == "Darwin"
           else [xvfb, "-displayfd", str(w_fd), "-screen", "0", "1280x960x24", "-nolisten", "tcp"])
    with xvfb_log.open("w") as err_stream:
        server = subprocess.Popen(cmd, stdout=err_stream, stderr=subprocess.STDOUT,
                                  pass_fds=(w_fd,), start_new_session=True)
    os.close(w_fd)
    try:
        chunks = []
        deadline = time.monotonic() + 15.0
        while time.monotonic() < deadline:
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
        run_step(output, dict(env, DISPLAY=disp), receipt, "run", [str(binary)])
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

    source = Path(__file__).with_name("check-split-layout.c").resolve()
    binary = output / "check-split-layout"
    library = find_library(prefix)
    system = platform.system()
    env = dict(os.environ, TMPDIR=str(output / "tmp"), LC_ALL="C",
               PYTHONDONTWRITEBYTECODE="1")
    env.pop("DISPLAY", None)
    env["DYLD_LIBRARY_PATH" if system == "Darwin" else "LD_LIBRARY_PATH"] = str(prefix / "lib")

    receipt = {
        "library": str(library), "library_sha256": sha256(library),
        "source": str(source), "source_sha256": sha256(source),
        "prefix": str(prefix), "output": str(output),
        "platform": system, "architecture": platform.machine(),
        "steps": [], "success": False,
    }
    started = time.monotonic()

    try:
        cc_cmd = shlex.split(os.environ.get("CC", "cc"))
        flags = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-g",
                 "-I" + str(prefix / "include"), "-L" + str(prefix / "lib"),
                 "-Wl,-rpath," + str(prefix / "lib")]
        if system == "Darwin":
            for inc in ("/opt/X11/include", "/opt/homebrew/include"):
                if Path(inc).is_dir():
                    flags.append("-I" + inc)
            for lib in ("/opt/X11/lib", "/opt/homebrew/lib"):
                if Path(lib).is_dir():
                    flags.append("-L" + lib)
        run_step(output, env, receipt, "compile",
                 [*cc_cmd, *flags, str(source), "-lXm", "-lXt", "-lX11", "-o", str(binary)])
        if system == "Darwin":
            run_step(output, env, receipt, "link", ["otool", "-L", str(binary)])
            if "libXm" not in (output / "link.log").read_text():
                raise RuntimeError("regression did not link libXm")
        else:
            run_step(output, env, receipt, "link", ["ldd", str(binary)])
            link_out = (output / "link.log").read_text()
            if "libXm.so" not in link_out or str(prefix / "lib") not in link_out:
                raise RuntimeError("regression did not link installed prefix libXm")
        run_with_xvfb(output, env, receipt, binary)
        if "PASS split-layout:" not in (output / "run.log").read_text():
            raise RuntimeError("regression did not report its pass marker")
        if system == "Linux" and all(shutil.which(t) for t in ("dbus-run-session", "xvfb-run", "gdbus", "dbus-monitor")):
            obs_py = output / "atspi_observer.py"
            obs_py.write_text(ATSPI_OBSERVER)
            rt_dir = output / "rt"
            rt_dir.mkdir(mode=0o700)
            obs_env = dict(env, XDG_RUNTIME_DIR=str(rt_dir), LC_ALL="C.UTF-8")
            obs_env.pop("WAYLAND_DISPLAY", None)
            obs_env.pop("NO_AT_BRIDGE", None)
            run_step(output, obs_env, receipt, "atspi_observer",
                     ["dbus-run-session", "--", "xvfb-run", "-a",
                      sys.executable, str(obs_py), str(binary), str(output)])
            if "PASS split-layout AT-SPI observer" not in (output / "atspi_observer.log").read_text():
                raise RuntimeError("AT-SPI observer did not report its pass marker")
        if sha256(library) != receipt["library_sha256"]:
            raise RuntimeError("library changed during qualification")
        receipt["success"] = True
    finally:
        receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        receipt["seconds"] = round(time.monotonic() - started, 3)
        (output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")

    print((output / "run.log").read_text().strip())
    obs_log = output / "atspi_observer.log"
    if obs_log.is_file():
        print(obs_log.read_text().strip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
