#!/usr/bin/env python3
"""Check that MWM builtin bindings tolerate a missing root-menu resource."""
from pathlib import Path

source = (Path(__file__).parents[2] / "clients" / "mwm" / "WmResource.c").read_text(
    encoding="utf-8"
)
key_def_start = source.index("#define BUILTINKEYBINDINGS")
key_def_end = source.index("const char builtinKeyBindings[] = BUILTINKEYBINDINGS", key_def_start)
assert "%" not in source[key_def_start:key_def_end]

start = source.index("if (pSD->keyBindings == builtinKeyBindingsName)")
end = source.index("#ifdef NO_MESSAGE_CATALOG", start)
region = source[start:end]
assert "ParseKeyStr (pSD, (unsigned char *)builtinKeyBindings);" in region
assert region.count('root_menu = pSD->rootMenu ? pSD->rootMenu : "DefaultRootMenu";') == 1
assert "snprintf(NULL, 0, builtinButtonBindings, root_menu)" in region
assert "(void)snprintf(buffer, bufferLength, builtinButtonBindings, root_menu);" in region
assert "sprintf(buffer" not in region
print("PASS MWM builtin bindings use a root-menu fallback")
