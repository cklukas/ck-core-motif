#!/usr/bin/env python3
"""Build and run the libFuzzer targets of the CK Core Motif parsers.

run-fuzz.py --list
run-fuzz.py --target NAME --seconds N --scratch DIR [--worktree DIR]
run-fuzz.py --all --replay [--scratch DIR] [--worktree DIR]

Every target fuzzes production parser code that reads untrusted data: UID
files, the editres wire protocol, compound string external formats, and the
resource converters.  The production sources are only read, never changed.

Two ways of building are used, depending on the parser:

  - the UID file reader is the real lib/Mrm, compiled unchanged with coverage
    instrumentation and linked with the stand-ins of mrm-stubs.c for Xlib,
    the Intrinsics and the widget library;
  - the other parsers sit inside large library sources, so the runner cuts the
    needed functions out of the production text (with exact anchors, and a
    message that names the anchor if the production source changed), writes
    them into DIR/build/NAME/production.h, and compiles that header with the
    fuzz-NAME.c harness, which holds the small stand-ins.

The headers that the toolkit build generates (Xm/Xm.h and the XmStrDefs
headers) are produced below DIR/build/inc, the same way the toolkit build does
(config/util/makestrs).  No toolkit build tree is needed.

The target is built with the clang of the environment variable CLANG (default:
the Homebrew clang, /opt/homebrew/opt/llvm/bin/clang, on macOS; the first
`clang` in PATH elsewhere) and -fsanitize=fuzzer,address,undefined.  On macOS
the X11 headers and libraries come from XQuartz (/opt/X11; XINCLUDE and XLIB
override), elsewhere from the system (pkg-config).  Undefined behaviour stops the run like an
address error does (-fno-sanitize-recover=undefined).  The corpus starts from
tests/fuzz/corpus/NAME; the grown corpus, the logs and the crash inputs stay
below DIR.  The exit status is 1 when a crash, a timeout or an out-of-memory
input was found.  Only one libFuzzer process runs, on one CPU, and the build is
sequential.

--replay runs each target once over every file of its corpus directory
(libFuzzer -runs=0: no mutation, no corpus growth) and prints one result line
per target; the exit status is 1 when any input crashes or a target does not
build.  The corpora hold the regression input of every fixed defect, so a replay
is the fast check that no fixed defect has come back.  --all applies the action
(a fuzzing run of --seconds, or --replay) to every target.  All targets build on
macOS and on Linux with clang 19.
"""
import argparse
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
IS_MACOS = sys.platform == "darwin"
MACOS_CLANG = "/opt/homebrew/opt/llvm/bin/clang"
MACOS_XINCLUDE = "/opt/X11/include"
MACOS_XLIB = "/opt/X11/lib"


def find_clang():
    """The compiler: $CLANG, else the Homebrew clang on macOS, else clang in PATH."""
    wanted = os.environ.get("CLANG") or (MACOS_CLANG if IS_MACOS else "clang")
    found = shutil.which(wanted)
    if not found:
        sys.exit(f"clang not found: {wanted} (set CLANG)")
    return found


def pkg_config(*args):
    """The words pkg-config prints, or None when it is missing or refuses."""
    try:
        r = subprocess.run(["pkg-config", *args], capture_output=True, text=True)
    except OSError:
        return None
    return shlex.split(r.stdout) if r.returncode == 0 else None


def x_include_flags():
    """Compiler flags for the X11 and Xt headers."""
    given = os.environ.get("XINCLUDE")
    if given:
        return ["-I", given]
    if IS_MACOS:
        return ["-I", MACOS_XINCLUDE]
    return pkg_config("--cflags", "x11", "xt") or []


def x_link_flags():
    """Linker flags for Xt and Xlib (XLIB names a directory that holds them)."""
    xlib = os.environ.get("XLIB") or (MACOS_XLIB if IS_MACOS else "")
    return (["-L" + xlib] if xlib else []) + ["-lXt", "-lX11"] + (["-Wl,-rpath," + xlib] if xlib else [])


def nm_undefined(obj):
    """The undefined symbols of OBJ, without the leading underscore of Mach-O names."""
    names = set()
    for line in sh(["nm", "-u", obj]).stdout.splitlines():
        if line.split():
            name = line.split()[-1]
            names.add(name[1:] if IS_MACOS else name)
    return names


# ---- extraction helpers --------------------------------------------------------

def function(text, name, source="source"):
    """Return the definition of the function NAME (not a prototype or a call):
    from its return type line to the closing brace in column 0.  The
    definition must be unique."""
    found = []
    for m in re.finditer(r"(?<![\w])" + re.escape(name) + r"[ \t]*\(", text):
        line_start = text.rfind("\n", 0, m.start()) + 1
        before = text[line_start:m.start()]
        if not re.fullmatch(r"[\w \t\*]*", before):
            continue                                   # a call or an expression
        if before.strip().startswith(("*", "/")):
            continue                                   # inside a comment
        if before.split() and before.split()[0] in ("return", "else", "case", "typedef"):
            continue
        brace = text.find("{", m.end())
        semi = text.find(";", m.end())
        if brace < 0 or (0 <= semi < brace):
            continue                                   # a prototype
        start = line_start
        if not before.strip():                         # the return type sits on the line above
            prev = text.rfind("\n", 0, start - 1) + 1
            above = text[prev:start - 1]
            if not (re.fullmatch(r"(?:static\s+)?[\w \t\*]+", above) and above.strip()):
                continue                               # a call that starts its line
            start = prev
        found.append(start)
    found = sorted(set(found))
    if len(found) != 1:
        sys.exit(f"{source}: definition of {name} found {len(found)} times, expected 1")
    start = found[0]
    end = text.index("\n}", start)
    end = text.find("\n", end + 1)
    return text[start:end if end >= 0 else len(text)] + "\n"


def functions(text, names, source):
    return "\n".join(function(text, n, source) for n in names)


def defines(text, names, source="source"):
    """Return the #define lines (with backslash continuations) of NAMES."""
    out = []
    for name in names:
        m = re.search(r"^[ \t]*#[ \t]*define[ \t]+" + re.escape(name) + r"\b(?:\([^)]*\))?(?:.*\\\n)*.*$", text, re.M)
        if not m:
            sys.exit(f"{source}: #define {name} not found")
        line = re.sub(r"/\*(?:(?!\*/).)*$", "", m.group(0))
        out.append(line.rstrip())
    return "\n".join(out) + "\n"


def between(text, start, end, source="source"):
    if text.count(start) < 1:
        sys.exit(f"{source}: anchor {start!r} not found")
    first = text.index(start)
    if end not in text[first:]:
        sys.exit(f"{source}: anchor {end!r} not found after {start!r}")
    return text[first:text.index(end, first)]


# ---- generated toolkit headers -------------------------------------------------

def sh(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        sys.exit("command failed: " + " ".join(shlex.quote(str(c)) for c in cmd[:3]) + " ...")
    return r


def prepare_includes(wt, scratch, clang):
    """Make DIR/build/inc: <Xm/...> and <Mrm/...> over the production headers,
    the generated Xm.h and XmStrDefs*.h, and an empty config.h.  Returns the
    path of the generated XmStrDefs.c."""
    build = scratch / "build"
    inc = build / "inc"
    gen = build / "gen"
    done = gen / "XmStrDefs.c"
    if done.exists() and (inc / "Xm" / "Xm.h").exists():
        return done
    for d in (inc / "Xm", inc / "Mrm", gen):
        d.mkdir(parents=True, exist_ok=True)
    for sub in ("Xm", "Mrm"):
        for h in sorted((wt / "lib" / sub).glob("*.h")):
            link = inc / sub / h.name
            if not link.exists() and not link.is_symlink():
                link.symlink_to(h)
    xm_h = inc / "Xm" / "Xm.h"
    if xm_h.is_symlink() or xm_h.exists():
        xm_h.unlink()
    shutil.copyfile(wt / "lib/Xm/Xm.h.in", xm_h)
    (inc / "config.h").write_text("/* generated by tests/fuzz/run-fuzz.py: nothing is configured */\n")
    for name in ("XmStrDefs.ht", "XmStrDefs22.ht", "XmStrDefs23.ht", "XmStrDefsI.ht", "XmStrDefs.ct"):
        shutil.copyfile(wt / "lib/Xm" / name, gen / name)
    # the default configuration: no compatibility with OpenMotif 2.2 names
    text = (wt / "lib/Xm/xmstring.list.in").read_text()
    text = re.sub(r"^@OM22_COMPATIBILITY_TRUE@", "!", text, flags=re.M)
    text = re.sub(r"^@OM22_COMPATIBILITY_FALSE@", "", text, flags=re.M)
    (gen / "xmstring.list").write_text(text)
    sh([clang, "-w", "-o", str(gen / "makestrs"), str(wt / "config/util/makestrs.c")])
    out = sh([str(gen / "makestrs"), "-f", "xmstring.list"], cwd=gen).stdout
    done.write_text(out)
    for h in ("XmStrDefs.h", "XmStrDefs22.h", "XmStrDefs23.h", "XmStrDefsI.h"):
        shutil.copyfile(gen / h, inc / "Xm" / h)
    return done


def cflags_common(scratch):
    return ["-fno-omit-frame-pointer", "-g", "-O1", "-std=gnu23", "-w", "-D_DEFAULT_SOURCE", "-D_DARWIN_C_SOURCE",
            "-DNO_MESSAGE_CATALOG", "-I", str(scratch / "build" / "inc"), *x_include_flags()]


_ASAN_AVAILABLE = None


def probe_asan(clang, scratch):
    """Check whether ASan binaries can initialize on this host (e.g. 39-bit VA
    AArch64 kernels cannot map ASan's 47-bit fixed kSpaceBeg)."""
    global _ASAN_AVAILABLE
    if _ASAN_AVAILABLE is not None:
        return _ASAN_AVAILABLE
    pdir = scratch / "build" / "asan-probe"
    pdir.mkdir(parents=True, exist_ok=True)
    src = pdir / "probe.c"
    exe = pdir / "probe"
    src.write_text("int main(void) { return 0; }\n")
    comp = subprocess.run([clang, "-fsanitize=address", "-o", str(exe), str(src)],
                          capture_output=True, text=True)
    if comp.returncode != 0:
        _ASAN_AVAILABLE = False
    else:
        runp = subprocess.run([str(exe)], capture_output=True, text=True,
                              env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0"))
        _ASAN_AVAILABLE = (runp.returncode == 0)
    if not _ASAN_AVAILABLE:
        print("note: AddressSanitizer unavailable on this host (allocator/VA init failed); "
              "running fuzzers with UBSan only", file=sys.stderr, flush=True)
    return _ASAN_AVAILABLE


def sanitize_flags(recover_ub=False):
    sans = "address,undefined" if _ASAN_AVAILABLE is not False else "undefined"
    return [f"-fsanitize={sans}",
            "-fsanitize-recover=undefined" if recover_ub else "-fno-sanitize-recover=undefined"]


def fuzzer_sanitize_flags(recover_ub=False):
    sans = "fuzzer,address,undefined" if _ASAN_AVAILABLE is not False else "fuzzer,undefined"
    return [f"-fsanitize={sans}",
            "-fsanitize-recover=undefined" if recover_ub else "-fno-sanitize-recover=undefined"]


# ---- targets -------------------------------------------------------------------

def compile_mrm_objects(wt, scratch, clang, recover_ub, fuzzer=True):
    """Compile the real lib/Mrm and the stand-ins below DIR/build/mrm-uid/obj.
    Without FUZZER the objects carry no coverage instrumentation (the tests of
    tests/automated link them with their own main).  Returns the object
    files, the compiler flags the compile and link need, and the linker flags
    for Xt and Xlib."""
    gendir = scratch / "build" / "mrm-uid"
    objdir = gendir / "obj"
    objdir.mkdir(parents=True, exist_ok=True)
    strdefs = prepare_includes(wt, scratch, clang)
    common = cflags_common(scratch)
    instr = sanitize_flags(recover_ub) + (["-fsanitize=fuzzer-no-link"] if fuzzer else [])
    objects = []

    def compile_one(src, obj, extra):
        cmd = [clang, "-c", *instr, *common, *extra, "-o", str(obj), str(src)]
        sh(cmd)
        objects.append(str(obj))

    for src in sorted((wt / "lib/Mrm").glob("*.c")):
        compile_one(src, objdir / (src.stem + ".o"), [])
    # the widget library entry points and class records that Mrm registers by name
    undefined = set()
    for obj in objects:
        undefined |= nm_undefined(obj)
    stub = ["/* generated by run-fuzz.py from the undefined symbols of lib/Mrm */",
            "#include <stddef.h>", "#include <X11/Intrinsic.h>", "#include <X11/IntrinsicP.h>",
            'Widget fuzz_new_widget(Widget);']
    for name in sorted(undefined):
        if re.fullmatch(r"XmCreate\w+", name):
            stub.append(f"Widget {name}(Widget p, String n, ArgList a, Cardinal c) "
                        "{ (void) n; (void) a; (void) c; return fuzz_new_widget(p); }")
        elif re.fullmatch(r"xm\w+ClassRec", name):
            # an opaque block, but with the class name that every real class record has:
            # the class lookup of Mrm compares names with the CoreClassPart
            class_name = "Xm" + name[2:-len("ClassRec")]
            stub.append(f'_Alignas(16) struct {{ CoreClassPart core_class; char rest[2048]; }} {name} = '
                        f'{{ {{ .class_name = "{class_name}" }} }};')
    (gendir / "widget-stubs.c").write_text("\n".join(stub) + "\n")
    compile_one(gendir / "widget-stubs.c", objdir / "widget-stubs.o", [])
    compile_one(HERE / "mrm-stubs.c", objdir / "mrm-stubs.o", ["-I", str(HERE)])
    compile_one(strdefs, objdir / "XmStrDefs.o", [])
    return objects, common, x_link_flags(), gendir


def build_mrm_uid(wt, scratch, clang, recover_ub):
    """The real lib/Mrm plus the stand-ins; returns the binary."""
    objects, common, xlink, gendir = compile_mrm_objects(wt, scratch, clang, recover_ub)
    binary = gendir / ("fuzz-mrm-uid-recover" if recover_ub else "fuzz-mrm-uid")
    cmd = [clang, *fuzzer_sanitize_flags(recover_ub),
           *common, "-I", str(HERE), "-o", str(binary), str(HERE / "fuzz-mrm-uid.c"), *objects,
           *xlink]
    sh(cmd)
    return binary


def make_mrm_seeds(wt, scratch, clang, outdir):
    """Link the seed writer against the same Mrm objects and write the seeds."""
    build_mrm_uid(wt, scratch, clang, False)
    gendir = scratch / "build" / "mrm-uid"
    objects = [str(p) for p in sorted((gendir / "obj").glob("*.o"))]
    binary = gendir / "mrm-make-seeds"
    sh([clang, *sanitize_flags(), *cflags_common(scratch), "-I", str(HERE), "-o", str(binary),
        str(HERE / "mrm-make-seeds.c"), *objects, *x_link_flags()])
    outdir.mkdir(parents=True, exist_ok=True)
    raw = scratch / "build" / "mrm-uid" / "seeds-raw"
    raw.mkdir(exist_ok=True)
    # the writer leaves padding of its buffers unwritten; zero it, so that the seeds are reproducible
    env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0:malloc_fill_byte=0:max_malloc_fill_size=1048576")
    sh([str(binary), str(raw)], env=env)
    for uid in sorted(raw.glob("*.uid")):
        coded = rle_zeros(uid.read_bytes())
        (outdir / (uid.stem + ".uidz")).write_bytes(coded)
        print(f"{uid.name}: {uid.stat().st_size} bytes, {len(coded)} coded")


def rle_zeros(data):
    """The input encoding of fuzz-mrm-uid.c: a zero byte and a count C stand for C + 1 zero bytes."""
    out = bytearray()
    i = 0
    while i < len(data):
        if data[i] == 0:
            n = 1
            while i + n < len(data) and data[i + n] == 0 and n < 256:
                n += 1
            out += bytes([0, n - 1])
            i += n
        else:
            out.append(data[i])
            i += 1
    return bytes(out)


XM_CORE_SOURCES = ["XmString", "XmStringFunc", "XmStringSeg", "XmStringObso", "XmRenderT", "XmTabList", "Direction",
                   "Xmos", "ResEncod", "ResInd"]


def compile_xm_core_objects(wt, scratch, clang, recover_ub, unity=False, fuzzer=True):
    """Compile the real compound string, render table, tab list and converter
    sources plus the stand-ins of xm-stubs.c below DIR/build/xm-core/obj.
    With UNITY the harness includes ResConvert.c itself.  Without FUZZER the
    objects carry no coverage instrumentation.  Returns the object files,
    the compiler flags the compile and link need, the linker flags for Xt and
    Xlib and the directory for generated files."""
    gendir = scratch / "build" / ("xm-unity" if unity else "xm-core")
    objdir = scratch / "build" / "xm-core" / "obj"
    objdir.mkdir(parents=True, exist_ok=True)
    gendir.mkdir(parents=True, exist_ok=True)
    strdefs = prepare_includes(wt, scratch, clang)
    # X11/Xlocale.h is not part of every X distribution; its content is <locale.h>
    shim = scratch / "build" / "shim" / "X11"
    shim.mkdir(parents=True, exist_ok=True)
    (shim / "Xlocale.h").write_text("#include <locale.h>\n")
    common = cflags_common(scratch) + ["-I", str(scratch / "build" / "shim"),
                                       "-I", str(scratch / "build" / "inc" / "Xm"), "-I", str(wt / "lib/Xm")]
    instr = sanitize_flags(recover_ub) + (["-fsanitize=fuzzer-no-link"] if fuzzer else [])
    objects = []

    def compile_one(src, obj, extra=()):
        if not obj.exists() or obj.stat().st_mtime < Path(src).stat().st_mtime:
            sh([clang, "-c", *instr, *common, *extra, "-o", str(obj), str(src)])
        objects.append(str(obj))

    # the converter harness includes ResConvert.c itself, to reach its static converters
    for stem in XM_CORE_SOURCES + ([] if unity else ["ResConvert"]):
        compile_one(wt / "lib/Xm" / f"{stem}.c", objdir / f"{stem}.o")
    compile_one(strdefs, objdir / "XmStrDefs.o")
    scan = list(objects)
    if unity:                  # the message strings that the included ResConvert.c names
        scan_obj = objdir / "ResConvert.scan.o"
        sh([clang, "-c", *common, "-o", str(scan_obj), str(wt / "lib/Xm/ResConvert.c")])
        scan.append(str(scan_obj))
    undefined = set()
    for obj in scan:
        undefined |= nm_undefined(obj)
    msgs = ["/* generated by run-fuzz.py: the message strings that the sources name */"]
    for name in sorted(undefined):
        if re.fullmatch(r"_XmMsg\w+", name):
            msgs.append(f"char {name}[] = \"{name}\";")
    (gendir / "messages.c").write_text("\n".join(msgs) + "\n")
    compile_one(gendir / "messages.c", objdir / ("messages-unity.o" if unity else "messages.o"))
    compile_one(HERE / "xm-stubs.c", objdir / "xm-stubs.o", ["-I", str(HERE)])
    compile_one(HERE / "xm-unreachable.c", objdir / "xm-unreachable.o")
    return objects, common, x_link_flags(), gendir


def build_xm_core(harness, unity=False):
    """The real compound string, render table, tab list and converter sources
    plus the stand-ins of xm-stubs.c, linked with the harness fuzz-NAME.c."""
    def build(wt, scratch, clang, recover_ub):
        objects, common, xlink, _ = compile_xm_core_objects(wt, scratch, clang, recover_ub, unity)
        gendir = scratch / "build" / harness
        gendir.mkdir(parents=True, exist_ok=True)
        binary = gendir / (f"fuzz-{harness}-recover" if recover_ub else f"fuzz-{harness}")
        cmd = [clang, *fuzzer_sanitize_flags(recover_ub),
               *common, "-I", str(HERE), "-I", str(wt / "lib/Xm"),
               "-o", str(binary), str(HERE / f"fuzz-{harness}.c"), *objects,
               *xlink]
        sh(cmd)
        return binary
    return build


def build_extracted(name, builder):
    def build(wt, scratch, clang, recover_ub):
        gen, extra = builder(wt)
        gendir = scratch / "build" / name
        gendir.mkdir(parents=True, exist_ok=True)
        prepare_includes(wt, scratch, clang)
        for fname, content in gen.items():
            (gendir / fname).write_text(content)
        binary = gendir / (f"fuzz-{name}-recover" if recover_ub else f"fuzz-{name}")
        cmd = [clang, *fuzzer_sanitize_flags(recover_ub),
               *cflags_common(scratch),
               f'-DFUZZ_TYPES_H="{gendir / "types.h"}"', f'-DFUZZ_PRODUCTION_H="{gendir / "production.h"}"',
               "-I", str(gendir), "-I", str(wt / "lib/Xm")]
        for d in extra.get("define", []):
            cmd += ["-D" + d]
        for inc in extra.get("include", []):
            cmd += ["-I", inc]
        cmd += [str(HERE / f"fuzz-{name}.c"), "-o", str(binary)]
        cmd += extra.get("link", [])
        sh(cmd)
        return binary
    return build


def extract_editres_wire(wt):
    src = "EditresCom.c"
    text = (wt / "lib/Xm" / src).read_text()
    types = between(text, "#define HEADER_SIZE", "#define EDITRES_MAX_REPLY", src)
    types += between(text, "#define EDITRES_MAX_CARD16", "typedef enum {\n    NormalResource", src)
    types += between(text, "/* The type of a request identifier. */", "#define streq(a,b)", src)
    types += "#include <X11/Xos.h>\n"
    prod = between(text, "#define WIRE_MIN_PATH_BYTES", "/************************************************************\n *\n * Writing a reply.", src) \
        if False else ""
    prod += functions(text, ["WireGet8", "WireGet16", "WireGetSigned16", "WireGet32", "WireGetBytes",
                             "WireGetString8"], src)
    prod += defines(text, ["WIRE_MIN_PATH_BYTES"], src)
    prod += functions(text, ["WireGetWidgetPath", "WireGetPathList"], src)
    prod += defines(text, ["ERROR_MESSAGE"], src)
    prod += functions(text, ["BuildEvent", "FreeEvent"], src)
    return {"types.h": types, "production.h": prod}, {}


XPM_SOURCES = [
    "XpmAttrib", "XpmCrBufFrI", "XpmCrDatFrI", "XpmCrIFrBuf", "XpmCrIFrDat",
    "XpmCrIFrP", "XpmCrPFrI", "XpmImage", "XpmInfo", "XpmRdFToBuf",
    "XpmRdFToI", "XpmWrFFrBuf", "XpmWrFFrI", "Xpmcreate", "Xpmdata",
    "Xpmhashtab", "Xpmmisc", "Xpmparse", "Xpmrgb", "Xpmscan",
]


def build_xpm_image(wt, scratch, clang, recover_ub):
    """The real lib/Xm/Xpm*.c parser and serializer sources, compiled unchanged."""
    gendir = scratch / "build" / "xpm-image"
    objdir = gendir / "obj"
    objdir.mkdir(parents=True, exist_ok=True)
    prepare_includes(wt, scratch, clang)
    common = cflags_common(scratch) + ["-I", str(scratch / "build" / "inc" / "Xm"),
                                       "-I", str(wt / "lib/Xm")]
    instr = sanitize_flags(recover_ub) + ["-fsanitize=fuzzer-no-link"]
    objects = []
    for stem in XPM_SOURCES:
        src = wt / "lib/Xm" / f"{stem}.c"
        obj = objdir / f"{stem}.o"
        if not obj.exists() or obj.stat().st_mtime < src.stat().st_mtime:
            sh([clang, "-c", *instr, *common, "-o", str(obj), str(src)])
        objects.append(str(obj))
    binary = gendir / ("fuzz-xpm-image-recover" if recover_ub else "fuzz-xpm-image")
    cmd = [clang, *fuzzer_sanitize_flags(recover_ub),
           *common, "-o", str(binary), str(HERE / "fuzz-xpm-image.c"), *objects, *x_link_flags()]
    sh(cmd)
    return binary


def extract_mwm_parsers(wt):
    src = "WmResParse.c"
    text = (wt / "clients/mwm" / src).read_text()
    types = between(text, "#define FIX_1127", "/*\n * include extern functions", src)
    types += between(text, "static FILE *cfileP = NULL;", "#endif /* WSM */\n\n\ntypedef struct {", src)
    types += between(text, "typedef struct {\n   char         *name;", "#endif /* !defined(WSM) || defined(MWM_QATS_PROTOCOL) */\n\n#ifdef MOTIF_ONE_DOT_ONE", src)
    types += "#endif\n"
    types += between(text, "static EventTableEntry buttonEvents[] =", "#ifdef PANELIST\ntypedef struct _ConfigFileStackEntry", src)
    types += between(text, "unsigned int buttonModifierMasks[] =", "/*\n * FUNCTION PARSER TABLE", src)
    prod = functions(text, ["StoreExclusion", "IsClientCommand"], src)
    prod += between(text, "enum { PRS_NO_STATE,", "#endif /* !defined(WSM) || defined(MWM_QATS_PROTOCOL) */\n\n\f\n/*************************************<->*************************************\n *\n *  ParseWmLabel", src)
    prod += functions(text, [
        "ParseWmFuncMaybeStrArg", "ParseWmFuncNoArg", "ParseWmFuncStrArg",
        "FreeMenuItem", "ParseWmFuncGrpArg", "ParseWmFuncNbrArg",
        "ParseWmFuncCCIArgs", "CopyParsedToken", "ParseContext",
        "GetNextLine",
    ], src)
    prod += between(text, "#ifdef WSM\nunsigned char *GetStringC", "} /* END OF FUNCTION GetString */", src) + "}\n"
    prod += functions(text, [
        "ParseBtnEvent", "ParseEvent",
        "ParseModifiers", "LookupModifier", "GetCCIModifier",
        "PrefixMenuItemLabel", "FixMenuItem", "ParseEventType",
        "ParseImmed", "ParseKeySym", "StrToNum", "StrToHex", "StrToOct",
        "ScanAlphanumeric", "ScanWhitespace", "ToLower",
        "AppendAccelText", "ProcessAccelText",
    ], src)
    wsm_dir = wt / "clients/mwm/WmWsmLib"
    extra = {
        "include": [str(wt / "clients/mwm"), str(wsm_dir)],
        "link": [
            str(wsm_dir / "wire.c"),
            str(wsm_dir / "pack.c"),
            str(wsm_dir / "free.c"),
            str(wsm_dir / "util.c"),
            *x_link_flags(),
        ],
    }
    return {"types.h": types, "production.h": prod}, extra


def extract_uil_wmd(wt):
    src = "UilDB.c"
    text = (wt / "clients/uil" / src).read_text()
    prod = between(text, "static FILE *dbfile;", "String init_wmd_path", src)
    prod += function(text, "init_wmd_path", src)
    extra = {
        "include": [str(wt / "tools/wml"), str(wt / "clients/uil")],
        "link": [*x_link_flags()],
    }
    return {"types.h": "/* unused */\n", "production.h": prod}, extra


def build_wayland_x11_server(wt, scratch, clang, recover_ub):
    """Compile the real lib/Xm/WaylandX11Server.c and lib/Xm/WaylandRender.c
    unchanged with in-memory Wayland/FreeType/Fontconfig header shims and
    pixman-1."""
    gendir = scratch / "build" / "wayland-x11-server"
    shim = gendir / "shim"
    objdir = gendir / "obj"
    for d in (shim / "xkbcommon", shim / "fontconfig", objdir):
        d.mkdir(parents=True, exist_ok=True)
    prepare_includes(wt, scratch, clang)

    # WaylandBackendI.h stores opaque Wayland/XKB pointers in XmWlWindow/XmWlServer;
    # WaylandX11Server.c and WaylandRender.c (with ft_inited == false) make no
    # runtime calls into libwayland, xkbcommon, Fontconfig, or FreeType.
    for empty_hdr in (
        "wayland-client.h",
        "wayland-cursor.h",
        "xkbcommon/xkbcommon.h",
        "wayland-xdg-shell-client-protocol.h",
        "wayland-xdg-decoration-client-protocol.h",
        "wayland-xdg-toplevel-icon-client-protocol.h",
        "wayland-xdg-activation-client-protocol.h",
        "wayland-tablet-v2-client-protocol.h",
        "wayland-cursor-shape-client-protocol.h",
        "wayland-primary-selection-client-protocol.h",
        "wayland-text-input-v3-client-protocol.h",
        "wayland-fractional-scale-client-protocol.h",
        "wayland-viewporter-client-protocol.h",
    ):
        (shim / empty_hdr).write_text("/* fuzz header shim */\n")

    (shim / "ft2build.h").write_text('#define FT_FREETYPE_H "ft-shim.h"\n')
    (shim / "ft-shim.h").write_text(
        "#include <stdint.h>\n"
        "typedef unsigned int FT_UInt;\n"
        "typedef unsigned long FT_ULong;\n"
        "typedef void *FT_Library;\n"
        "#define FT_LOAD_DEFAULT 0\n"
        "#define FT_LOAD_RENDER  4\n"
        "#define FT_PIXEL_MODE_MONO 1\n"
        "#define FT_PIXEL_MODE_GRAY 2\n"
        "typedef struct { unsigned int rows, width; int pitch; unsigned char *buffer; unsigned char pixel_mode; } FT_Bitmap;\n"
        "typedef struct { long x, y; } FT_Vector;\n"
        "typedef struct { long width, height, horiBearingX, horiBearingY; } FT_Glyph_Metrics;\n"
        "typedef struct FT_GlyphSlotRec_ { FT_Vector advance; FT_Glyph_Metrics metrics; FT_Bitmap bitmap; int bitmap_left, bitmap_top; } *FT_GlyphSlot;\n"
        "typedef struct { long ascender, descender; } FT_Size_Metrics;\n"
        "typedef struct { FT_Size_Metrics metrics; } *FT_Size;\n"
        "typedef struct FT_FaceRec_ { FT_Size size; FT_GlyphSlot glyph; } *FT_Face;\n"
        "static inline int FT_Init_FreeType(FT_Library *l) { (void)l; return 1; }\n"
        "static inline int FT_Done_FreeType(FT_Library l) { (void)l; return 0; }\n"
        "static inline int FT_Done_Face(FT_Face f) { (void)f; return 0; }\n"
        "static inline int FT_New_Face(FT_Library l, const char *p, long i, FT_Face *f) { (void)l; (void)p; (void)i; (void)f; return 1; }\n"
        "static inline int FT_Set_Pixel_Sizes(FT_Face f, FT_UInt w, FT_UInt h) { (void)f; (void)w; (void)h; return 0; }\n"
        "static inline FT_UInt FT_Get_Char_Index(FT_Face f, FT_ULong c) { (void)f; (void)c; return 0; }\n"
        "static inline int FT_Load_Glyph(FT_Face f, FT_UInt g, int fl) { (void)f; (void)g; (void)fl; return 1; }\n"
    )
    (shim / "fontconfig" / "fontconfig.h").write_text(
        "typedef unsigned char FcChar8;\n"
        "typedef void FcPattern;\n"
        "typedef enum { FcResultMatch = 0, FcResultNoMatch = 1 } FcResult;\n"
        "#define FC_FAMILY \"family\"\n"
        "#define FC_PIXEL_SIZE \"pixelsize\"\n"
        "#define FC_WEIGHT \"weight\"\n"
        "#define FC_SLANT \"slant\"\n"
        "#define FC_FILE \"file\"\n"
        "#define FC_INDEX \"index\"\n"
        "#define FC_WEIGHT_REGULAR 80\n"
        "#define FC_WEIGHT_BOLD 200\n"
        "#define FC_SLANT_ROMAN 0\n"
        "#define FC_SLANT_ITALIC 100\n"
        "#define FcMatchPattern 0\n"
        "static inline int FcInit(void) { return 1; }\n"
        "static inline FcPattern *FcPatternCreate(void) { return 0; }\n"
        "static inline void FcPatternDestroy(FcPattern *p) { (void)p; }\n"
        "static inline int FcPatternAddString(FcPattern *p, const char *o, const FcChar8 *s) { (void)p; (void)o; (void)s; return 0; }\n"
        "static inline int FcPatternAddDouble(FcPattern *p, const char *o, double v) { (void)p; (void)o; (void)v; return 0; }\n"
        "static inline int FcPatternAddInteger(FcPattern *p, const char *o, int v) { (void)p; (void)o; (void)v; return 0; }\n"
        "static inline int FcConfigSubstitute(void *c, FcPattern *p, int k) { (void)c; (void)p; (void)k; return 0; }\n"
        "static inline void FcDefaultSubstitute(FcPattern *p) { (void)p; }\n"
        "static inline FcPattern *FcFontMatch(void *c, FcPattern *p, FcResult *r) { (void)c; (void)p; if (r) *r = FcResultNoMatch; return 0; }\n"
        "static inline FcResult FcPatternGetString(const FcPattern *p, const char *o, int n, FcChar8 **s) { (void)p; (void)o; (void)n; (void)s; return FcResultNoMatch; }\n"
        "static inline FcResult FcPatternGetInteger(const FcPattern *p, const char *o, int n, int *v) { (void)p; (void)o; (void)n; (void)v; return FcResultNoMatch; }\n"
    )

    pix_cf = pkg_config("--cflags", "pixman-1")
    pix_lf = pkg_config("--libs", "pixman-1")
    if not pix_cf or not pix_lf:
        sys.exit("pixman-1 development files not found (pkg-config pixman-1)")

    common = (
        ["-DHAVE_WAYLAND_BACKEND=1", "-I", str(shim), *cflags_common(scratch), "-I", str(wt / "lib/Xm"), *pix_cf]
    )
    instr = sanitize_flags(recover_ub) + ["-fsanitize=fuzzer-no-link"]
    objects = []
    for stem in ("WaylandX11Server", "WaylandRender"):
        src = wt / "lib/Xm" / f"{stem}.c"
        obj = objdir / f"{stem}.o"
        if not obj.exists() or obj.stat().st_mtime < src.stat().st_mtime:
            sh([clang, "-c", *instr, *common, "-o", str(obj), str(src)])
        objects.append(str(obj))

    binary = gendir / ("fuzz-wayland-x11-server-recover" if recover_ub else "fuzz-wayland-x11-server")
    cmd = [
        clang,
        *fuzzer_sanitize_flags(recover_ub),
        *common,
        "-o",
        str(binary),
        str(HERE / "fuzz-wayland-x11-server.c"),
        *objects,
        *pix_lf,
        "-lm",
    ]
    sh(cmd)
    return binary


def build_image_cache(wt, scratch, clang, recover_ub):
    """Compile the real lib/Xm/ImageCache.c, ReadImage.c, Hash.c, and Xpm*.c
    unchanged with the headless stand-ins of fuzz-image-cache.c."""
    gendir = scratch / "build" / "image-cache"
    objdir = gendir / "obj"
    objdir.mkdir(parents=True, exist_ok=True)
    strdefs = prepare_includes(wt, scratch, clang)
    shim = scratch / "build" / "shim" / "X11"
    shim.mkdir(parents=True, exist_ok=True)
    (shim / "Xlocale.h").write_text("#include <locale.h>\n")
    common = cflags_common(scratch) + [
        "-I", str(scratch / "build" / "shim"),
        "-I", str(scratch / "build" / "inc" / "Xm"),
        "-I", str(wt / "lib/Xm"),
    ]
    instr = sanitize_flags(recover_ub) + ["-fsanitize=fuzzer-no-link"]
    objects = []

    def compile_one(src, obj):
        if not obj.exists() or obj.stat().st_mtime < Path(src).stat().st_mtime:
            sh([clang, "-c", *instr, *common, "-o", str(obj), str(src)])
        objects.append(str(obj))

    for stem in ["ImageCache", "ReadImage", "Hash", *XPM_SOURCES]:
        compile_one(wt / "lib/Xm" / f"{stem}.c", objdir / f"{stem}.o")
    compile_one(strdefs, objdir / "XmStrDefs.o")

    undefined = set()
    for obj in objects:
        undefined |= nm_undefined(obj)
    msgs = ["/* generated by run-fuzz.py: _XmMsg* strings referenced by ImageCache.c */"]
    for name in sorted(undefined):
        if re.fullmatch(r"_XmMsg\w+", name):
            msgs.append(f'char {name}[] = "{name}";')
    (gendir / "messages.c").write_text("\n".join(msgs) + "\n")
    compile_one(gendir / "messages.c", objdir / "messages.o")

    binary = gendir / ("fuzz-image-cache-recover" if recover_ub else "fuzz-image-cache")
    cmd = [
        clang,
        *fuzzer_sanitize_flags(recover_ub),
        *common,
        "-o", str(binary),
        str(HERE / "fuzz-image-cache.c"),
        *objects,
        *x_link_flags(),
        "-lm",
    ]
    sh(cmd)
    return binary


UIL_COMMON_SOURCES = [
    "UilCmd", "UilDiags", "UilKeyTab", "UilLexAna", "UilLstLst",
    "UilP2Out", "UilP2Reslv", "UilSarComp", "UilSarExp", "UilSarInc",
    "UilSarMod", "UilSarObj", "UilSarProc", "UilSarVal", "UilSrcSrc",
    "UilSymNam", "UilSymStor", "UilData", "UilLstMac", "UilSemVal",
    "UilSemCSet", "UilDB",
]


def build_uil_grammar(wt, scratch, clang, recover_ub):
    """Generate the WML tables and YACC parser below DIR/build/uil-grammar and
    compile the real clients/uil callable compiler (-DCALLABLE) unchanged."""
    gendir = scratch / "build" / "uil-grammar"
    wmldir = gendir / "wml"
    uil_inc = gendir / "inc" / "uil"
    objdir = gendir / "obj"
    for d in (wmldir, uil_inc, objdir):
        d.mkdir(parents=True, exist_ok=True)
    prepare_includes(wt, scratch, clang)
    xm_objects, _, xlink, _ = compile_xm_core_objects(wt, scratch, clang, recover_ub, unity=False, fuzzer=True)

    yacc = shutil.which("bison") or shutil.which("yacc")
    flex = shutil.which("flex") or shutil.which("lex")
    if not yacc or not flex:
        sys.exit("bison/yacc and flex/lex are required to build uil-grammar")
    yacc_cmd = [yacc, "-y"] if Path(yacc).name.startswith("bison") else [yacc]

    wml_src = wt / "tools/wml"
    uil_src = wt / "clients/uil"
    wml_stamp = wmldir / "wml.done"
    if not wml_stamp.exists():
        sh([*yacc_cmd, "-d", "-o", str(wmldir / "Uil.c"), str(wml_src / "Uil.y")])
        shutil.copyfile(wmldir / "Uil.h", wmldir / "UilLexPars.h")
        shutil.copyfile(wmldir / "Uil.c", wmldir / "UilLexPars.c")
        sh([flex, "-o", str(wmldir / "wmllex.c"), str(wml_src / "wmllex.l")])
        sh([*yacc_cmd, "-d", "-o", str(wmldir / "wmlparse.c"), str(wml_src / "wmlparse.y")])
        sh([flex, "-o", str(wmldir / "wmluiltok.c"), str(wml_src / "wmluiltok.l")])

        host_cc = [clang, "-w", "-O1", "-I", str(wmldir), "-I", str(wml_src),
                   "-I", str(scratch / "build" / "inc"), *x_include_flags()]
        sh([*host_cc, "-o", str(wmldir / "wmluiltok"), str(wmldir / "wmluiltok.c")])
        wml_tool_srcs = [
            str(wmldir / "wmlparse.c"),
            *[str(wml_src / f"{s}.c") for s in (
                "wml", "wmloutkey", "wmlouth", "wmloutmm", "wmloutp1",
                "wmlresolve", "wmlsynbld", "wmlutils")],
        ]
        sh([*host_cc, "-o", str(wmldir / "wml"), *wml_tool_srcs])
        tok_out = sh([str(wmldir / "wmluiltok")], cwd=wmldir,
                     input_bytes=(wml_src / "Uil.y").read_bytes()) if False else None
        with open(wml_src / "Uil.y", "rb") as fin, open(wmldir / "tokens.dat", "wb") as fout:
            subprocess.run([str(wmldir / "wmluiltok")], stdin=fin, stdout=fout, cwd=wmldir, check=True)
        sh([str(wmldir / "wml"), str(wml_src / "motif.wml")], cwd=wmldir)
        wml_stamp.write_text("ok\n")

    for hdr in ("Uil.h", "UilSymGl.h", "UilSymDef.h", "UilDef.h"):
        shutil.copyfile(uil_src / hdr, uil_inc / hdr)
    shutil.copyfile(wml_src / "UilDBDef.h", uil_inc / "UilDBDef.h")
    shutil.copyfile(wml_src / "UilDBDef.h", wmldir / "UilDBDef.h")

    shim = scratch / "build" / "shim" / "X11"
    shim.mkdir(parents=True, exist_ok=True)
    (shim / "Xlocale.h").write_text("#include <locale.h>\n")
    # Prevent UilDiags.c from overriding ASan/UBSan SIGBUS/SIGFPE handlers
    no_sig_hdr = gendir / "uil-nosig.h"
    no_sig_hdr.write_text("#include <signal.h>\n#undef signal\n#define signal(s, h) (SIG_DFL)\n")

    common = cflags_common(scratch) + [
        "-DCALLABLE",
        f'-DLIBDIR="{wmldir}"',
        f'-DINCDIR="{gendir / "inc"}"',
        "-I", str(gendir / "inc"),
        "-I", str(wt / "include"),
        "-I", str(wmldir),
        "-I", str(wml_src),
        "-I", str(uil_src),
        "-I", str(scratch / "build" / "shim"),
        "-I", str(scratch / "build" / "inc" / "Xm"),
        "-I", str(wt / "lib/Xm"),
        "-I", str(wt / "lib"),
    ]
    instr = sanitize_flags(recover_ub) + ["-fsanitize=fuzzer-no-link"]
    objects = []

    def compile_uil_obj(src, obj, extra=()):
        if not obj.exists() or obj.stat().st_mtime < Path(src).stat().st_mtime:
            sh([clang, "-c", *instr, *common, *extra, "-o", str(obj), str(src)])
        objects.append(str(obj))

    for mrm_src in sorted((wt / "lib/Mrm").glob("*.c")):
        compile_uil_obj(mrm_src, objdir / f"mrm_{mrm_src.stem}.o")
    for stem in UIL_COMMON_SOURCES:
        extra = ("-include", str(no_sig_hdr)) if stem == "UilDiags" else ()
        compile_uil_obj(uil_src / f"{stem}.c", objdir / f"{stem}.o", extra)
    compile_uil_obj(wmldir / "UilLexPars.c", objdir / "UilLexPars.o")
    compile_uil_obj(uil_src / "UilMain.c", objdir / "UilParser.o")

    all_objs = list(objects) + list(xm_objects)
    defined = set()
    for obj in all_objs:
        for line in sh(["nm", obj]).stdout.splitlines():
            parts = line.split()
            if len(parts) >= 3 and parts[1] not in ("U", "u"):
                nm = parts[2]
                defined.add(nm[1:] if IS_MACOS and nm.startswith("_") else nm)
    undefined = set()
    for obj in all_objs:
        undefined |= nm_undefined(obj)
    missing = undefined - defined

    stub_lines = [
        "/* generated by run-fuzz.py for uil-grammar Mrm/Xm external references */",
        "#include <stddef.h>",
        "#include <stdlib.h>",
        "#include <string.h>",
        "#include <X11/Intrinsic.h>",
        "#include <X11/IntrinsicP.h>",
        "#include <Xm/Xm.h>",
    ]
    for name in sorted(missing):
        if re.fullmatch(r"XmCreate\w+", name):
            stub_lines.append(
                f"Widget {name}(Widget p, String n, ArgList a, Cardinal c) "
                "{ (void)p; (void)n; (void)a; (void)c; return NULL; }")
        elif re.fullmatch(r"xm\w+ClassRec", name):
            class_name = "Xm" + name[2:-len("ClassRec")]
            stub_lines.append(
                f'_Alignas(16) struct {{ CoreClassPart core_class; char rest[2048]; }} {name} = '
                f'{{ {{ .class_name = "{class_name}" }} }};')
        elif re.fullmatch(r"_XmCreate\w+", name):
            stub_lines.append(
                f"Widget {name}(Widget p, String n, ArgList a, Cardinal c) "
                "{ (void)p; (void)n; (void)a; (void)c; return NULL; }")
        elif name == "XmGetTearOffControl":
            stub_lines.append("Widget XmGetTearOffControl(Widget m) { (void)m; return NULL; }")
        elif name == "XmGetPixmapByDepth":
            stub_lines.append(
                "Pixmap XmGetPixmapByDepth(Screen *s, char *n, Pixel fg, Pixel bg, int d) "
                "{ (void)s; (void)n; (void)fg; (void)bg; (void)d; return 1; }")
        elif name == "_XmConvertUnits":
            stub_lines.append(
                "int _XmConvertUnits(Screen *s, int d, int ft, int fv, int tt) "
                "{ (void)s; (void)d; (void)ft; (void)tt; return fv; }")
        elif name == "_XmConvertFloatUnitsToIntUnits":
            stub_lines.append(
                "int _XmConvertFloatUnitsToIntUnits(int t, float v, int *it, float *iv, int df) "
                "{ (void)df; *it = t; *iv = v; return 1; }")
    (gendir / "uil-stubs.c").write_text("\n".join(stub_lines) + "\n")
    compile_uil_obj(gendir / "uil-stubs.c", objdir / "uil-stubs.o")

    binary = gendir / ("fuzz-uil-grammar-recover" if recover_ub else "fuzz-uil-grammar")
    cmd = [
        clang,
        *fuzzer_sanitize_flags(recover_ub),
        *common,
        "-o", str(binary),
        str(HERE / "fuzz-uil-grammar.c"),
        *objects,
        *xm_objects,
        *xlink,
        "-lm",
    ]
    sh(cmd)
    return binary


def extract_transfer_payloads(wt):
    src = "Transfer.c"
    text = (wt / "lib/Xm" / src).read_text()
    prod = defines(text, ["XM_URI_LIST_MAX_BYTES", "XM_URI_LIST_MAX_COUNT", "XM_PNG_MAX_DIMENSION"], src)
    prod += functions(text, [
        "xm_hex_nibble",
        "XmeParseUriList",
        "XmeFreeUriList",
        "XmeFormatUriList",
        "XmeUriToLocalPath",
        "xm_read_be32",
        "XmeValidatePngData",
    ], src)
    return {"types.h": "/* unused */\n", "production.h": prod}, {"link": [*x_link_flags()]}


def build_svg_loader(wt, scratch, clang, recover_ub):
    """Compile the real lib/Xm/Svg.c rasterizer unchanged against librsvg-2.0
    and cairo with a headless X11 Screen/Visual stand-in."""
    gendir = scratch / "build" / "svg-loader"
    gendir.mkdir(parents=True, exist_ok=True)
    prepare_includes(wt, scratch, clang)
    rsvg_cf = pkg_config("--cflags", "librsvg-2.0", "cairo")
    rsvg_lf = pkg_config("--libs", "librsvg-2.0", "cairo")
    if not rsvg_cf or not rsvg_lf:
        sys.exit("librsvg-2.0 and cairo development files not found (pkg-config librsvg-2.0 cairo)")
    binary = gendir / ("fuzz-svg-loader-recover" if recover_ub else "fuzz-svg-loader")
    cmd = [
        clang,
        *fuzzer_sanitize_flags(recover_ub),
        *cflags_common(scratch),
        "-I", str(wt / "lib/Xm"),
        *rsvg_cf,
        "-o", str(binary),
        str(HERE / "fuzz-svg-loader.c"),
        *rsvg_lf,
        *x_link_flags(),
        "-lm",
    ]
    sh(cmd)
    return binary


TARGETS = {
    "xmstring-stream": ("XmString external format: XmCvtByteStreamToXmString with the ASN.1 length and component "
                        "readers, then walk, copy, concatenate and write back (lib/Xm/XmString.c, compiled unchanged)",
                        build_xm_core("xmstring-stream")),
    "xmstring-ct": ("ISO-2022 Compound Text & XmStringParseText: XmCvtCTToXmString, XmCvtXmStringToCT, "
                    "XmStringParseText and XmStringUnparse (lib/Xm/ResEncod.c, lib/Xm/XmString.c, compiled unchanged)",
                    build_xm_core("xmstring-ct")),
    "xm-converters": ("resource converters that parse user strings: tab list, render table, font list, key symbol "
                      "and character set tables, string tables, lists, positions (lib/Xm/ResConvert.c)",
                      build_xm_core("xm-converters", unity=True)),
    "editres-wire": ("Editres wire protocol request parser: header, strings, widget paths, request decoders "
                     "(lib/Xm/EditresCom.c)", build_extracted("editres-wire", extract_editres_wire)),
    "mrm-uid": ("UID file reader of the resource manager: header, index tree, literal, colour, icon, widget "
                "records (lib/Mrm, compiled unchanged)", build_mrm_uid),
    "xpm-image": ("XPM image and metadata parser and round-trip serializer: XpmCreateXpmImageFromBuffer, "
                  "XpmCreateBufferFromXpmImage, XpmCreateDataFromXpmImage (lib/Xm/Xpm*.c, compiled unchanged)",
                  build_xpm_image),
    "image-cache": ("ImageCache & ReadImage XBM bitmap, symbolic-color XPM, mask installation, and HiDPI scaled "
                    "pixmap pipeline (lib/Xm/ImageCache.c, ReadImage.c, Hash.c, Xpm*.c, compiled unchanged)",
                    build_image_cache),
    "mwm-parsers": ("MWM workspace wire protocol and .mwmrc configuration token, event, context, command and "
                    "accelerator parsers (clients/mwm/WmWsmLib, clients/mwm/WmResParse.c)",
                    build_extracted("mwm-parsers", extract_mwm_parsers)),
    "uil-wmd": ("UIL binary widget meta-language database (.wmd) reader: globals, headers, byte/short/int/string "
                "tables (clients/uil/UilDB.c)", build_extracted("uil-wmd", extract_uil_wmd)),
    "uil-grammar": ("UIL source grammar, lexical analyzer, semantic validator, and UID compiler via callable Uil() "
                    "(clients/uil/Uil*.c, tools/wml/Uil.y, lib/Mrm, compiled unchanged)",
                    build_uil_grammar),
    "wayland-x11-server": ("native Wayland backend X11r11 & XRender wire protocol server: handshake, BIG-REQUESTS, "
                           "core opcodes, RENDER, SHAPE, XFIXES, RANDR, XINERAMA (lib/Xm/WaylandX11Server.c, "
                           "lib/Xm/WaylandRender.c, compiled unchanged)", build_wayland_x11_server),
    "transfer-payloads": ("WP-50 XDND/clipboard text/uri-list parser, file:// local-path decoder, formatter, and "
                          "PNG payload validator (lib/Xm/Transfer.c)",
                          build_extracted("transfer-payloads", extract_transfer_payloads)),
    "svg-loader": ("WP-05 bounded SVG rasterization loader via librsvg/cairo and headless XImage conversion "
                   "(lib/Xm/Svg.c, compiled unchanged)", build_svg_loader),
}


# ---- run -----------------------------------------------------------------------

def find_worktree(given):
    return Path(given).resolve() if given else HERE.parents[1]


def run(name, seconds, scratch, wt, clang, recover_ub=False):
    binary = TARGETS[name][1](wt, scratch, clang, recover_ub)
    seeds = HERE / "corpus" / name
    work = scratch / "corpus" / name
    crashes = scratch / "crashes" / name
    logs = scratch / "logs"
    for d in (work, crashes, logs):
        d.mkdir(parents=True, exist_ok=True)
    tmp = scratch / "tmp"
    tmp.mkdir(exist_ok=True)
    symbolizer = Path(clang).with_name("llvm-symbolizer")
    env = dict(os.environ, TMPDIR=str(tmp),
               **({"ASAN_SYMBOLIZER_PATH": str(symbolizer)} if symbolizer.exists() else {}),
               ASAN_OPTIONS="detect_leaks=0:abort_on_error=0:symbolize=1:strict_memcmp=0",
               UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=" + ("0" if recover_ub else "1"))
    before = set(p.name for p in crashes.iterdir())
    cmd = [str(binary), "-max_len=4096", "-rss_limit_mb=2048", "-timeout=5", f"-max_total_time={seconds}",
           f"-artifact_prefix={crashes}/", "-print_final_stats=1", str(work), str(seeds)]
    print("+ " + " ".join(shlex.quote(c) for c in cmd), flush=True)
    log = logs / f"{name}.log"
    with open(log, "w") as out:
        proc = subprocess.run(cmd, env=env, stdout=out, stderr=subprocess.STDOUT, cwd=scratch)
    text = log.read_text(errors="replace")
    tail = [l for l in text.splitlines() if l.startswith("#") or l.startswith("stat::")]
    print("\n".join(tail[-14:]))
    new = sorted(p for p in crashes.iterdir() if p.name not in before and not p.name.startswith("min-"))
    for crash in new:
        minimized = crashes / ("min-" + crash.name)
        mcmd = [str(binary), "-minimize_crash=1", "-max_total_time=30", "-timeout=5", "-rss_limit_mb=2048",
                f"-exact_artifact_path={minimized}", str(crash)]
        # no symbolizer while minimizing: every run of a crashing input would wait for it
        menv = dict(env, ASAN_OPTIONS=env["ASAN_OPTIONS"].replace("symbolize=1", "symbolize=0"))
        with open(logs / f"{name}-minimize.log", "a") as mlog:
            subprocess.run(mcmd, env=menv, stdout=mlog, stderr=subprocess.STDOUT, cwd=scratch)
        print(f"crash input: {crash}" + (f" (minimized: {minimized})" if minimized.exists() else ""))
    seen = []
    if recover_ub:
        for l in text.splitlines():
            if "runtime error:" in l and l not in seen:
                seen.append(l)
        for l in seen:
            print("undefined behaviour: " + l)
    print(f"log: {log}")
    if new or proc.returncode or seen:
        print(f"{name}: FOUND {len(new)} crash input(s), libFuzzer exit status {proc.returncode}")
        return 1
    print(f"{name}: no crash in {seconds} s")
    return 0


def replay(name, scratch, wt, clang):
    """Run the target once over every file of its corpus directory, without
    mutation (libFuzzer -runs=0).  Prints one result line; returns 1 on a crash."""
    binary = TARGETS[name][1](wt, scratch, clang, False)
    seeds = HERE / "corpus" / name
    inputs = [p for p in seeds.rglob("*") if p.is_file()]
    if not inputs:
        print(f"{name}: replay FAILED: no corpus files in {seeds}")
        return 1
    crashes = scratch / "crashes" / name
    logs = scratch / "logs"
    tmp = scratch / "tmp"
    for d in (crashes, logs, tmp):
        d.mkdir(parents=True, exist_ok=True)
    symbolizer = Path(clang).with_name("llvm-symbolizer")
    env = dict(os.environ, TMPDIR=str(tmp),
               **({"ASAN_SYMBOLIZER_PATH": str(symbolizer)} if symbolizer.exists() else {}),
               ASAN_OPTIONS="detect_leaks=0:abort_on_error=0:symbolize=1:strict_memcmp=0",
               UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1")
    # an input longer than -max_len would be cut, so the cap follows the largest file
    max_len = max(4096, max(p.stat().st_size for p in inputs))
    cmd = [str(binary), "-runs=0", f"-max_len={max_len}", "-rss_limit_mb=2048", "-timeout=5",
           f"-artifact_prefix={crashes}/", str(seeds)]
    print("+ " + " ".join(shlex.quote(c) for c in cmd), flush=True)
    log = logs / f"{name}-replay.log"
    with open(log, "w") as out:
        proc = subprocess.run(cmd, env=env, stdout=out, stderr=subprocess.STDOUT, cwd=scratch)
    if proc.returncode:
        text = log.read_text(errors="replace")
        sys.stdout.write("\n".join(text.splitlines()[-40:]) + "\n")
        print(f"{name}: replay FAILED: libFuzzer exit status {proc.returncode} over {len(inputs)} input(s), "
              f"log {log}")
        return 1
    print(f"{name}: replay ok, {len(inputs)} input(s)")
    return 0


def run_target(args, name, scratch, wt, clang):
    """Run one target for --all or --target; a failed build or extraction is a
    failure of that target only."""
    try:
        if args.replay:
            return replay(name, scratch, wt, clang)
        return run(name, args.seconds, scratch, wt, clang, args.recover_ub)
    except SystemExit as e:
        print(f"{name}: {'replay ' if args.replay else ''}FAILED: {e.code}")
        return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true", help="list the targets")
    ap.add_argument("--target", choices=sorted(TARGETS))
    ap.add_argument("--all", action="store_true", help="apply the action to every target")
    ap.add_argument("--replay", action="store_true",
                    help="run each target once over every file of its corpus directory (libFuzzer -runs=0, no "
                         "mutation) and exit 1 if any input crashes; --scratch defaults to a temporary directory")
    ap.add_argument("--seconds", type=int, default=60)
    ap.add_argument("--scratch", type=Path, help="directory for the build, corpus, logs and crashes")
    ap.add_argument("--recover-ub", action="store_true",
                    help="report undefined behaviour and go on; the first report of each location is listed")
    ap.add_argument("--make-seeds", type=Path, metavar="OUTDIR",
                    help="mrm-uid: write the seed UID files to OUTDIR with the resource manager's writer "
                         "(the committed seeds in corpus/mrm-uid were made this way)")
    ap.add_argument("--worktree", type=Path, default=None, help="checkout to read the production sources from")
    args = ap.parse_args()
    if args.list:
        for name, (description, _) in sorted(TARGETS.items()):
            print(f"{name:20} {description}")
        return 0
    if args.make_seeds:
        if not args.scratch:
            ap.error("--scratch is required")
        make_mrm_seeds(find_worktree(args.worktree), args.scratch.resolve(), find_clang(),
                       args.make_seeds.resolve())
        return 0
    if bool(args.target) == args.all:
        ap.error("exactly one of --target and --all is required")
    if not args.scratch and not args.replay:
        ap.error("--scratch is required")
    clang = find_clang()
    own_scratch = None
    if args.scratch:
        scratch = args.scratch.resolve()
        scratch.mkdir(parents=True, exist_ok=True)
    else:
        tmp_base = os.environ.get("TMPDIR")
        if IS_MACOS and (not tmp_base or tmp_base.startswith(("/tmp", "/private/tmp", "/var/folders"))):
            for candidate in (Path("/Volumes/S8T/tmp"), Path("/Volumes/PRO-BLADE/tmp")):
                if candidate.parent.exists():
                    candidate.mkdir(parents=True, exist_ok=True)
                    tmp_base = str(candidate)
                    break
        own_scratch = scratch = Path(tempfile.mkdtemp(prefix="ck-fuzz-replay-", dir=tmp_base)).resolve()
    wt = find_worktree(args.worktree)
    probe_asan(clang, scratch)
    try:
        status = 0
        for name in ([args.target] if args.target else sorted(TARGETS)):
            status |= run_target(args, name, scratch, wt, clang)
        return status
    finally:
        if own_scratch:
            shutil.rmtree(own_scratch, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
