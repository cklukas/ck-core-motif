#!/usr/bin/env python3
"""Keep legacy Text line-table reflow allocation failure-safe."""

from pathlib import Path

source = (Path(__file__).resolve().parents[2] / "lib" / "Xm" / "Text.c").read_text()
start = source.index("\nRefigureLines(XmTextWidget tw)\n")
end = source.index("\n}\n", start)
region = source[start:end]

assert "#include <stdint.h>" in source
assert "oldNumLines < 0 || oldNumLines > INT_MAX - 2" in region
assert "SIZE_MAX / sizeof(LineRec)" in region
assert "UINT_MAX / sizeof(LineRec)" in region
assert "tw->text.needs_refigure_lines = TRUE" in region
assert "tw->text.in_refigure_lines = FALSE" in region
assert "resized_line == NULL" in region
assert "requested_lines * sizeof(LineRec)" in region
assert "InitializeLineTable" in source
assert "SIZE_MAX / sizeof(XmTextLineTableRec)" in source
assert "line_table == NULL" in source
assert "temp_index > UINT_MAX - tw->text.total_lines" in source
assert "new_table == NULL" in source
assert "new_size > UINT_MAX - TABLE_INCREMENT" in source
assert "num_lines <= 0" in source
assert "cur_index < (unsigned int)num_lines" in source
assert "cur_index > (unsigned int)tw->text.total_lines" in source
assert "if (table_size >= 0 && cur_index >= (unsigned int)table_size)" in source
assert "int new_size = table_size;" in source
assert "new_size > INT_MAX - TABLE_INCREMENT" in source
print("PASS Text line-table reflow allocation guard")
