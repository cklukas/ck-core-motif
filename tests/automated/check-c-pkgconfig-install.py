#!/usr/bin/env python3
"""Verify C pkg-config metadata templates and unconditional install rules."""
from pathlib import Path

root = Path(__file__).parents[2]
configure = (root / "configure.ac").read_text(encoding="utf-8")
makefile = (root / "Makefile.am").read_text(encoding="utf-8")

expected = {
    "ckmotif-9.pc.in": ("Name: ckmotif", "Requires: x11, xt", "Libs: -L${libdir} -lXm"),
    "ckmotif-mrm-9.pc.in": ("Name: ckmotif-mrm", "Requires: ckmotif-9", "Libs: -L${libdir} -lMrm"),
    "ckmotif-uil-9.pc.in": ("Name: ckmotif-uil", "Requires: ckmotif-mrm-9", "Libs: -L${libdir} -lUil"),
}

for filename, tokens in expected.items():
    path = root / filename
    assert path.is_file(), f"missing {filename}"
    text = path.read_text(encoding="utf-8")
    assert "Version: @CKMOTIF_VERSION@" in text, filename
    assert "Cflags: -I${includedir}" in text, filename
    for token in tokens:
        assert token in text, (filename, token)

assert "AC_CONFIG_FILES([ckmotif-9.pc ckmotif-mrm-9.pc ckmotif-uil-9.pc ckmotif++-9.pc])" in configure
assert "EXTRA_DIST += ckmotif-9.pc.in ckmotif-mrm-9.pc.in ckmotif-uil-9.pc.in" in makefile
assert "pkgconfig_DATA = ckmotif-9.pc ckmotif-mrm-9.pc ckmotif-uil-9.pc" in makefile
assert makefile.index("pkgconfig_DATA = ckmotif-9.pc ckmotif-mrm-9.pc ckmotif-uil-9.pc") < makefile.index("if CXX_SUPPORT")

print("PASS C pkg-config metadata templates and install contract")
