#!/usr/bin/env python3
"""Check MWM builtin binding buffers validate root-menu sizing."""

from pathlib import Path


source = (Path(__file__).parents[2] / "clients" / "mwm" / "WmResource.c").read_text(
    encoding="utf-8"
)
key_def_start = source.index("#define BUILTINKEYBINDINGS")
key_def_end = source.index("const char builtinKeyBindings[] = BUILTINKEYBINDINGS", key_def_start)
assert "%" not in source[key_def_start:key_def_end]

key = source[source.index("if (pSD->keyBindings == builtinKeyBindingsName)") : source.index("    else\n    {", source.index("if (pSD->keyBindings == builtinKeyBindingsName)"))]
assert "ParseKeyStr (pSD, (unsigned char *)builtinKeyBindings);" in key

button = source[source.index("if (pSD->buttonBindings == builtinButtonBindingsName)") : source.index("#ifdef NO_MESSAGE_CATALOG", source.index("if (pSD->buttonBindings == builtinButtonBindingsName)"))]
assert "snprintf(NULL, 0, builtinButtonBindings, root_menu)" in button
assert "messageLength < 0 || (size_t)messageLength >= UINT_MAX" in button
assert "bufferLength = (size_t)messageLength + 1;" in button
assert "snprintf(buffer, bufferLength, builtinButtonBindings, root_menu)" in button
assert "XtMalloc((Cardinal)bufferLength)" in button

print("MWM builtin binding buffer sizing is checked")
