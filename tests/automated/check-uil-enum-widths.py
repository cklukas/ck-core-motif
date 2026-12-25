#!/usr/bin/env python3
"""Check UIL parser enum-to-legacy-field boundaries are explicit and unsigned."""
from pathlib import Path

root = Path(__file__).parents[2]
symdef = (root / "clients" / "uil" / "UilSymDef.h").read_text()
def_obj_start = symdef.index("typedef struct _sym_def_obj_entry_type")
def_obj = symdef[def_obj_start:symdef.index("} sym_def_obj_entry_type;", def_obj_start)]
assert "unsigned char" in def_obj and "b_object_info;" in def_obj
assert "unsigned char" in def_obj and "b_variant_info;" in def_obj
assert "\n    char\t" not in def_obj

source = (root / "clients" / "uil" / "UilSarMod.c").read_text()
start = source.index("void\tsar_process_module_variant")
end = source.index("void\tsar_save_section_source", start)
variant = source[start:end]
section = source[end:source.index("\n}\n", end)]

assert "diag_object_text ((int)obj_type)" in variant
assert "diag_tag_text ((int)obj_variant)" in variant
assert "obj_type > (unsigned int)uil_max_object" in variant
assert "obj_type > UCHAR_MAX || obj_variant > UCHAR_MAX" in variant
assert "uil_urm_variant[obj_type] = (unsigned short)obj_variant;" in variant
assert "b_object_info = (unsigned char)obj_type;" in variant
assert "b_variant_info = (unsigned char)obj_variant;" in variant
assert "section_entry->header.b_type = (unsigned char)section_type;" in section
print("UIL enum narrowing boundaries are explicit and unsigned")
