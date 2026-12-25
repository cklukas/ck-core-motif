#!/usr/bin/env python3
"""Verify 2.4.1 UIL/Mrm hardening contracts:
1. Unsigned module OBJECTS = class IDs (>127 safe on signed-char platforms).
2. Zero-initialized Mrm IDB record and index-split buffers (no uninitialized
   heap bytes leaked into generated .uid binaries).
3. Non-debug UIL internal-error diagnostics preserve error_text.
"""

from pathlib import Path

root = Path(__file__).parents[2]

# 1. UIL signed-char overflow on OBJECTS = module defaults
symdef = (root / "clients" / "uil" / "UilSymDef.h").read_text(encoding="utf-8")
def_obj_start = symdef.index("typedef struct _sym_def_obj_entry_type")
def_obj = symdef[def_obj_start:symdef.index("} sym_def_obj_entry_type;", def_obj_start)]
assert "unsigned char" in def_obj and "b_object_info;" in def_obj
assert "unsigned char" in def_obj and "b_variant_info;" in def_obj

sarmod = (root / "clients" / "uil" / "UilSarMod.c").read_text(encoding="utf-8")
mod_start = sarmod.index("void\tsar_process_module_variant")
mod_end = sarmod.index("void\tsar_save_section_source", mod_start)
mod_body = sarmod[mod_start:mod_end]
assert "obj_type > (unsigned int)uil_max_object" in mod_body
assert "sym_az_module_entry->az_def_obj->next == NULL" in mod_body
assert "def_obj_entry->b_object_info = (unsigned char)obj_type;" in mod_body
assert "def_obj_entry->b_variant_info = (unsigned char)obj_variant;" in mod_body
assert "(char)obj_type" not in mod_body
assert "(char)obj_variant" not in mod_body

# 2. Zero-initialized Mrm .uid buffers
ibuf = (root / "lib" / "Mrm" / "MrmIbuffer.c").read_text(encoding="utf-8")
get_start = ibuf.index("Idb__BM_GetBuffer (")
get_body = ibuf[get_start:ibuf.index("\n}", get_start)]
assert "(IDBDummyRecord *) XtCalloc(1, sizeof(IDBDummyRecord))" in get_body
assert "(IDBDummyRecord *) XtMalloc(sizeof(IDBDummyRecord))" not in get_body
init_start = ibuf.index("Idb__BM_InitRecord (")
init_body = ibuf[init_start:ibuf.index("\n}", init_start)]
assert "memset((*buffer_return)->IDB_record, 0, sizeof(IDBDummyRecord));" in init_body

iindexw = (root / "lib" / "Mrm" / "MrmIindexw.c").read_text(encoding="utf-8")
assert "(char *) XtCalloc (1, IDBIndexLeafFreeMax)" in iindexw
assert "(char *) XtCalloc (1, IDBIndexNodeFreeMax)" in iindexw
assert "XtMalloc (IDBIndexLeafFreeMax)" not in iindexw
assert "XtMalloc (IDBIndexNodeFreeMax)" not in iindexw

mrmctx = (root / "lib" / "Mrm" / "Mrmcontext.c").read_text(encoding="utf-8")
assert "memset ((*context_id_return)->data_buffer, 0, (size_t)size) ;" in mrmctx
assert "memset (newbuf + context_id->buffer_size, 0," in mrmctx
assert "memset (newbuf, 0, (size_t)requested_size) ;" in mrmctx

# 2b. No uninitialized Bison mid-rule semantic stack slots in tools/wml/Uil.y
import re
uily = (root / "tools" / "wml" / "Uil.y").read_text(encoding="utf-8")
rules = re.sub(r"/\*.*?\*/", "", uily.split("\n%%\n")[1], flags=re.S)
i = 0
n = len(rules)
uninit_midrules = []
while i < n:
    if rules[i] == "{":
        start = i
        depth = 1
        i += 1
        while i < n and depth > 0:
            if rules[i] == "{":
                depth += 1
            elif rules[i] == "}":
                depth -= 1
            i += 1
        action = rules[start:i]
        j = i
        while j < n and rules[j] in " \t\n\r":
            j += 1
        rest = rules[j:]
        is_end_of_rule = (
            not rest
            or rest[0] in (";", "|")
            or bool(re.match(r"[A-Za-z_][A-Za-z0-9_]*\s*:", rest))
        )
        if not is_end_of_rule:
            if "$$ = gz_yynullval" not in action and not re.search(r"\$\$\s*=\s*\$\d+", action):
                uninit_midrules.append(action)
    else:
        i += 1
assert not uninit_midrules, f"uninitialized mid-rule actions in Uil.y: {uninit_midrules}"

# 3. Non-debug UIL internal-error diagnostics preserve error_text
defi = (root / "clients" / "uil" / "UilDefI.h").read_text(encoding="utf-8")
assert_start = defi.index("/*\n**\n**  Assert Macro")
assert_end = defi.index("/*\n**\n**  _error and _okay macro", assert_start)
assert_block = defi[assert_start:assert_end]
assert "diag_issue_internal_error( (__text));" in assert_block
assert "diag_issue_internal_error( NULL );" not in assert_block

diags = (root / "clients" / "uil" / "UilDiags.c").read_text(encoding="utf-8")
handler_start = diags.index("void\tdiag_handler(")
handler_end = diags.index("void\tdiag_issue_internal_error(", handler_start)
handler_body = diags[handler_start:handler_end]
assert "#if debug_version" not in handler_body
assert "diag_issue_internal_error( error_text );" in handler_body

internal_start = handler_end
internal_end = diags.index("\n}\n", internal_start)
internal_body = diags[internal_start:internal_end]
assert "if (error_text != NULL && error_text[0] != '\\0')" in internal_body
assert "d_bug_check" in internal_body
assert "Uil_message_count[ uil_k_error_status ] > 0" in internal_body

# 3b. Callable Uil() restores caller signal handlers on longjmp unwind as well
#     as normal completion, without clobbering saved handlers across nested calls.
uilmain = (root / "clients" / "uil" / "UilMain.c").read_text(encoding="utf-8")
unwind_start = uilmain.index("longjmp return from setjmp")
unwind_body = uilmain[unwind_start:uilmain.index("static void UilWrapup", unwind_start)]
assert "diag_restore_diagnostics();" in unwind_body
assert "static\tboolean\thandlers_stored = FALSE;" in diags
restore_start = diags.index("diag_restore_diagnostics(void)")
restore_body = diags[restore_start:]
assert "if (!handlers_stored)" in restore_body
assert "handlers_stored = FALSE;" in restore_body

# 4. Runtime harness avoids post-Uil() doing_exit reliance, single-read pipe races,
#    stderr fd clobbering, and Linux-only X11/locale flags.
runner = (root / "tests" / "automated" / "run-uil-mrm-hardening.py").read_text(encoding="utf-8")
assert "/nonexistent-uil-diag-init.uil" not in runner
assert "capture_message_cb" in runner
assert "trigger_status_cb" in runner
assert "real-libuil-cb-probe" in runner
assert "real-libuil-root-cause-probe" in runner
assert "errno == EINTR" in runner
assert "pfd[1] != STDERR_FILENO && pfd[1] != STDOUT_FILENO" in runner
assert "sentinel_signal_handler" in runner
assert "/opt/X11/include" in runner
assert "/opt/X11/lib" in runner
assert 'locale_name = "C" if system == "Darwin" else "C.UTF-8"' in runner

print("PASS UIL/Mrm 2.4.1 hardening source contracts")
