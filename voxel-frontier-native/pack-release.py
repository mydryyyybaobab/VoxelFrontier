#!/usr/bin/env python3
"""Stage only source/build inputs and synthetic QA. No saves, keys or profiles."""
import argparse, hashlib, shutil, zipfile
from pathlib import Path
native=Path(__file__).resolve().parent
parser=argparse.ArgumentParser()
parser.add_argument("destination",type=Path,help="new empty staging directory")
args=parser.parse_args()
dst=args.destination.resolve()
if dst.exists():
    raise SystemExit("destination must not exist")
dst.mkdir()
files=set()
for p in native.iterdir():
    if p.is_file() and (p.suffix in {".h",".c",".cpp",".inc",".sh",".py"} or p.name in {"README.md","PARITY.md","FONT-LICENSE.txt","GO-MATH-RAND-LICENSE.txt"}):
        files.add(p)
for dirname,suffixes in [
    ("Android",{".java",".cpp",".h",".mk",".xml",".sh"}),("core",{".cpp",".h",".md"}),("platform",{".rs",".cpp",".h",".md",".sh"}),("Vita",{".md",".txt"}),
    ("qa",{".c",".cpp",".h",".sh",".py",".go",".mjs",".txt",".md"}),
    ("vendor/SDL2-2.30.12",{".h",".txt"}),
]:
    for p in (native/dirname).rglob("*"):
        if p.is_file() and p.suffix in suffixes and "checkpoint" not in p.name and p.name!="release-safety-review.md":
            files.add(p)
files.add(native/"vendor/sdl.tar.gz")
manifest=[]
for p in sorted(files):
    rel=p.relative_to(native)
    if p.is_symlink() or any(x.startswith(".") for x in rel.parts):
        raise SystemExit("unexpected path: "+str(rel))
    q=dst/rel
    q.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(p,q)
    manifest.append(f"{hashlib.sha256(q.read_bytes()).hexdigest()}  {rel.as_posix()}")
(dst/"SOURCE-SHA256.txt").write_text("\n".join(manifest)+"\n",encoding="utf-8")
print(f"Staged {len(files)} source, build, license and synthetic QA files.")
