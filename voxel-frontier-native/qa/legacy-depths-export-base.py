"""Derive the test-only base method from authoritative Go source."""
import sys
from pathlib import Path
src = Path(sys.argv[1]).read_text()
name = "func (w *World) generateDepths(cx, cz int) *Chunk {"
end = "\n\t// Clip every structure cuboid"
before = src.split(name, 1)[1].split(end, 1)
assert len(before) == 2 and "Decorations originate" in before[0]
Path(sys.argv[2]).write_text(
    "package main\n\n" + name.replace("generateDepths", "generateDepthsBaseQA") +
    before[0] + "\n\treturn c\n}\n"
)
