#!/usr/bin/env python3
"""Verify installed ckmotif-9, ckmotif-mrm-9, and ckmotif-uil-9 pkg-config consumers."""
from __future__ import annotations

import argparse
import datetime
import json
import os
from pathlib import Path
import platform
import shlex
import subprocess


def run(output: Path, env: dict[str, str], receipt: dict, name: str,
        cmd: list[str]) -> str:
    proc = subprocess.run(cmd, cwd=output, env=env, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = output / f"{name}.log"
    log.write_text(proc.stdout)
    receipt["steps"].append({"name": name, "command": cmd,
                             "exit": proc.returncode, "log": str(log)})
    if proc.returncode != 0:
        print(proc.stdout, end="")
        raise SystemExit(proc.returncode)
    return proc.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    args = parser.parse_args()

    prefix = args.prefix.resolve(strict=True)
    output = args.out.resolve()
    if output.exists():
        parser.error("--out must be fresh")
    output.mkdir(parents=True)
    (output / "tmp").mkdir()

    pc_dir = prefix / "lib/pkgconfig"
    for pc in ("ckmotif-9.pc", "ckmotif-mrm-9.pc", "ckmotif-uil-9.pc"):
        if not (pc_dir / pc).is_file():
            raise SystemExit(f"missing installed pkg-config file: {pc_dir / pc}")

    existing_pc = os.environ.get("PKG_CONFIG_PATH", "")
    pc_path = f"{pc_dir}:{existing_pc}" if existing_pc else str(pc_dir)
    if platform.system() == "Darwin":
        pc_path = f"{pc_path}:/opt/X11/lib/pkgconfig"

    env = dict(os.environ, TMPDIR=str(output / "tmp"), PKG_CONFIG_PATH=pc_path)
    lib_dir = str(prefix / "lib")
    if platform.system() == "Darwin":
        env["DYLD_LIBRARY_PATH"] = lib_dir
    else:
        env["LD_LIBRARY_PATH"] = lib_dir

    receipt = {
        "started_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "prefix": str(prefix),
        "output": str(output),
        "steps": [],
        "success": False,
    }

    consumers = [
        (
            "ckmotif-9",
            "libXm",
            """
#include <Xm/Xm.h>
#include <stdio.h>
int main(void) {
    printf("xm=%d expected=%d abi=%d\\n", xmUseVersion, XmVersion, XmABI_VERSION);
    return (xmUseVersion == XmVersion && XmABI_VERSION == 9) ? 0 : 1;
}
""",
        ),
        (
            "ckmotif-mrm-9",
            "libMrm",
            """
#include <Mrm/MrmPublic.h>
#include <stdio.h>
int main(void) {
    MrmInitialize();
    puts("mrm=ok");
    return 0;
}
""",
        ),
        (
            "ckmotif-uil-9",
            "libUil",
            """
#include <uil/UilDef.h>
#include <stdio.h>
int main(void) {
    printf("uil_max_object=%d\\n", uil_max_object);
    return uil_max_object > 127 ? 0 : 1;
}
""",
        ),
    ]

    try:
        for pkg, lib_stem, code in consumers:
            ver = run(output, env, receipt, f"modversion-{pkg}",
                      ["pkg-config", "--modversion", pkg]).strip()
            assert ver, f"empty version for {pkg}"
            cflags = shlex.split(run(output, env, receipt, f"cflags-{pkg}",
                                     ["pkg-config", "--cflags", pkg]))
            libs = shlex.split(run(output, env, receipt, f"libs-{pkg}",
                                   ["pkg-config", "--libs", pkg]))
            src = output / f"consumer-{pkg}.c"
            exe = output / f"consumer-{pkg}"
            src.write_text(code, encoding="utf-8")
            compile_cmd = [args.cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
                           *cflags, str(src), *libs,
                           f"-Wl,-rpath,{lib_dir}", "-o", str(exe)]
            run(output, env, receipt, f"compile-{pkg}", compile_cmd)
            if platform.system() == "Linux":
                ldd_out = run(output, env, receipt, f"ldd-{pkg}", ["ldd", str(exe)])
                expected_so = str(prefix / "lib" / f"{lib_stem}.so.9")
                assert expected_so in ldd_out, f"{expected_so} missing in ldd:\n{ldd_out}"
            run(output, env, receipt, f"run-{pkg}", [str(exe)])

        receipt["success"] = True
    finally:
        receipt["ended_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        (output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")

    print("PASS run-c-pkgconfig-consumers: ckmotif-9, ckmotif-mrm-9, ckmotif-uil-9")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
