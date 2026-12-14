"""Enforce dependency direction and compile-language boundaries."""
import json
import re
import sys
from pathlib import Path
root, build = map(Path, sys.argv[1:3])
for folder in ("src/core", "src/service"):
    for file in (root / folder).glob("*.[ch]"):
        text = file.read_text(encoding="utf8")
        assert not re.search(r'#\s*include\s*[<"](?:Q[A-Zt]|Qt|.*ui/)', text), file
        if folder == "src/core":
            assert not re.search(r'#\s*include.*service', text), file
for file in (root / "ui").glob("*"):
    if file.suffix not in (".cpp", ".h"): continue
    text = file.read_text(encoding="utf8")
    assert not re.search(r'\bcore_[a-z_]+\s*\(', text), file
    assert not re.search(r'#\s*include.*(?:core\.h|service_internal|src/)', text), file
for command in json.loads((build / "compile_commands.json").read_text()):
    source = command["file"].replace("\\", "/")
    if "/src/core/" in source or "/src/service/" in source:
        assert "gcc.exe" in command["command"] and "-std=c23" in command["command"], command
        assert "/Qt/" not in command["command"], command
    if "/ui/" in source:
        assert "c++.exe" in command["command"] and "-std=c++17" in command["command"], command
print("PASS C89 ABI compilation, C23 core/service and C++17 UI boundaries")
