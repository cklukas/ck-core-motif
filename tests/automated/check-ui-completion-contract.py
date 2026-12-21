#!/usr/bin/env python3
"""Source-contract guard for the WP-14 UI-thread completion API."""
from __future__ import annotations

from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
HEADER = (ROOT / "lib" / "Xm" / "Completion.h").read_text(encoding="utf-8")
IMPL = (ROOT / "lib" / "Xm" / "Completion.c").read_text(encoding="utf-8")
XMALL = (ROOT / "lib" / "Xm" / "XmAll.h").read_text(encoding="utf-8")
XM_MAKEFILE = (ROOT / "lib" / "Xm" / "Makefile.am").read_text(encoding="utf-8")
ELIST = (ROOT / "lib" / "Xm" / "libXm.elist").read_text(encoding="utf-8")
MAN3_PAGE = ROOT / "doc" / "man" / "man3" / "XmCompletionChannel.3"
MAN3_MAKEFILE = (ROOT / "doc" / "man" / "man3" / "Makefile.am").read_text(encoding="utf-8")
DOC_PAGE = ROOT / "docs" / "ui-thread-completion.md"
CKDOCS_YML = (ROOT / "ckdocs.yml").read_text(encoding="utf-8")

PUBLIC_SYMBOLS = (
    "XmCompletionChannelCreate",
    "XmCompletionChannelRef",
    "XmCompletionChannelUnref",
    "XmCompletionChannelShutdown",
    "XmCompletionChannelIsClosed",
    "XmCompletionChannelGetPendingCount",
    "XmCompletionChannelDrain",
    "XmCompletionChannelPost",
    "XmCompletionTokenCreate",
    "XmCompletionTokenRef",
    "XmCompletionTokenUnref",
    "XmCompletionTokenCancel",
    "XmCompletionTokenIsCancelled",
    "XmCompletionTargetCreate",
    "XmCompletionTargetRef",
    "XmCompletionTargetUnref",
    "XmCompletionTargetInvalidate",
    "XmCompletionTargetIsAlive",
    "XmCompletionTargetGetWidget",
)

errors: list[str] = []

for forbidden in ("<pthread.h>", "<stdatomic.h>"):
    if forbidden in HEADER:
        errors.append(f"lib/Xm/Completion.h must not expose {forbidden} in public header")

if "#include <Xm/Completion.h>" not in XMALL:
    errors.append("lib/Xm/XmAll.h missing #include <Xm/Completion.h>")
if "Completion.h" not in XM_MAKEFILE or "Completion.c" not in XM_MAKEFILE:
    errors.append("lib/Xm/Makefile.am missing Completion.h / Completion.c")

for sym in PUBLIC_SYMBOLS:
    if sym not in HEADER:
        errors.append(f"lib/Xm/Completion.h missing declaration: {sym}")
    if sym not in IMPL:
        errors.append(f"lib/Xm/Completion.c missing definition: {sym}")
    if f"public {sym}" not in ELIST:
        errors.append(f"lib/Xm/libXm.elist missing export: public {sym}")

if not MAN3_PAGE.is_file():
    errors.append("missing doc/man/man3/XmCompletionChannel.3")
else:
    if "XmCompletionChannel.3" not in MAN3_MAKEFILE:
        errors.append("XmCompletionChannel.3 missing from doc/man/man3/Makefile.am")
    mandoc = shutil.which("mandoc")
    if mandoc:
        res = subprocess.run([mandoc, "-Tlint", "-Wwarning", str(MAN3_PAGE)],
                             capture_output=True, text=True)
        if res.returncode != 0:
            errors.append(f"mandoc lint failed for XmCompletionChannel.3:\n{res.stdout}{res.stderr}")

if not DOC_PAGE.is_file():
    errors.append("missing docs/ui-thread-completion.md")
if "docs/ui-thread-completion.md" not in CKDOCS_YML:
    errors.append("docs/ui-thread-completion.md missing from ckdocs.yml")

if errors:
    raise SystemExit("FAIL WP-14 completion contract:\n  " + "\n  ".join(errors))

print(f"PASS WP-14 completion API contract: {len(PUBLIC_SYMBOLS)} symbols, header, man3, and docs verified")
