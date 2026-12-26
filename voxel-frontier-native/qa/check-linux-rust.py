#!/usr/bin/env python3
"""Run the actual Rust-fronted SDL client with disposable worlds (no network)."""
from __future__ import annotations
import hashlib
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import struct


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def bmp_size(path):
    data=path.read_bytes()
    assert data[:2]==b"BM" and len(data)>54, path
    width,height=struct.unpack_from("<ii",data,18)
    assert width>100 and height>100 and len(set(data[54:]))>100, path
    return width,height


def main():
    if len(sys.argv)!=4:
        raise SystemExit("usage: check-linux-rust.py <binary> <qa-capture.so> <new-output-dir>")
    binary=pathlib.Path(sys.argv[1]).resolve(strict=True)
    capture=pathlib.Path(sys.argv[2]).resolve(strict=True)
    output=pathlib.Path(sys.argv[3]).resolve()
    output.mkdir(parents=False,exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="vf12-rust-qa-",dir=output) as temp:
        root=pathlib.Path(temp)
        home=root/"home"
        home.mkdir()
        env={"PATH":os.environ.get("PATH","/usr/bin:/bin"),"HOME":str(home),
             "XDG_DATA_HOME":str(home/"data"),"XDG_CONFIG_HOME":str(home/"config"),
             "XDG_CACHE_HOME":str(home/"cache"),"SDL_VIDEODRIVER":"dummy","SDL_AUDIODRIVER":"dummy"}
        def run(args, *, screen=None, code=0):
            child_env=env.copy()
            if screen:
                child_env.update(LD_PRELOAD=str(capture),VF_QA_CAPTURE_FILE=str(output/(screen+".bmp")))
            result=subprocess.run([os.fsencode(binary),*(os.fsencode(x) for x in args)],cwd=root,env=child_env,
                stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30)
            assert result.returncode==code,(args,result.returncode,result.stdout,result.stderr)
            if screen:
                print(f"real SDL {screen} {bmp_size(output/(screen+'.bmp'))}: normal exit 0")
            return result.stdout.decode("utf-8","replace")
        assert "frontend=rust" in run(["--frontend-info"])
        assert "core_abi=1" in run(["--frontend-info"])
        assert "Rust" in run(["--version"])
        assert "--world" in run(["--help"])
        run(["--world"],code=2)
        run(["--import-go","old.json","new.vfs","-1"],code=2)
        run(["--bogus"],code=2)
        assert not list(home.rglob("*"))
        for args,screen in [([],"title"),(["--new-world-menu"],"new-world"),(["--coop-menu"],"coop"),(["--local-coop-menu"],"direct-coop")]:
            run(args,screen=screen)
        assert len({digest(output/(name+".bmp")) for name in ["title","new-world","coop","direct-coop"]})==4
        assert not [p for p in home.rglob("*") if p.is_file()], "menus unexpectedly wrote save/profile files"
        worlds=root/"миры с пробелами"
        worlds.mkdir()
        src=worlds/"оригинал.vfs"
        assert "Native SDL smoke OK" in run(["--smoke",src])
        assert src.is_file()
        original_hash=digest(src)
        dest=worlds/"копия ; literal.vfs"
        shutil.copyfile(src,dest)
        paired=pathlib.Path(str(src)+".vfbase")
        if paired.exists():
            shutil.copyfile(paired,pathlib.Path(str(dest)+".vfbase"))
        run(["--world",dest],screen="existing-world")
        assert digest(src)==original_hash
        raw=os.fsencode(worlds)+b"/invalid-utf8-\xff.vfs"
        assert "Native SDL smoke OK" in run(["--smoke",raw])
        assert os.path.isfile(raw)
        print("real Unicode + non-UTF8 save paths, original unchanged; CLI invalid inputs rejected")
        # A synthetic symlink must not allow the caller to touch the original.
        link=worlds/"link.vfs"
        link.symlink_to(src.name)
        run(["--world",link],code=1)
        assert digest(src)==original_hash and link.is_symlink()
        bad=root/"bad-go.json"
        bad.write_text("{invalid",encoding="ascii")
        old=digest(bad)
        run(["--list-import",bad],code=1)
        assert digest(bad)==old
        print("symlink world refused and malformed Go snapshot refused, source bytes unchanged")
    print("Rust executable entrypoint: PASS; temporary worlds removed; only screenshot outputs retained.")

if __name__=="__main__":
    main()
