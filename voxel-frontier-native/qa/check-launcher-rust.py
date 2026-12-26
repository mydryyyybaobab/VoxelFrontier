#!/usr/bin/env python3
"""Exercise the user's existing Launcher 1.0 QA launch handlers with Rust Native.
Launcher source must be obtained separately; only synthetic profiles are used."""
import hashlib
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    if len(sys.argv)!=5:
        raise SystemExit("usage: check-launcher-rust.py <launcher-qa> <game> <qa-capture.so> <new-output-dir>")
    launcher,binary,capture=[pathlib.Path(x).resolve(strict=True) for x in sys.argv[1:4]]
    output=pathlib.Path(sys.argv[4]).resolve();output.mkdir(exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="vf12-launcher-",dir=output) as temp:
        root=pathlib.Path(temp); home=root/"home"; home.mkdir()
        env={"PATH":os.environ.get("PATH","/usr/bin:/bin"),"HOME":str(home),"XDG_DATA_HOME":str(home/"data"),
             "XDG_CONFIG_HOME":str(home/"config"),"XDG_CACHE_HOME":str(home/"cache"),"SDL_VIDEODRIVER":"dummy","SDL_AUDIODRIVER":"dummy"}
        def run(exe,args,name=None):
            child=env.copy()
            if name: child.update(LD_PRELOAD=str(capture),VF_QA_CAPTURE_FILE=str(output/(name+".bmp")))
            p=subprocess.run([exe,*map(str,args)],env=child,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30)
            assert p.returncode==0,(args,p.returncode,p.stdout,p.stderr)
            if name: assert (output/(name+".bmp")).read_bytes()[:2]==b"BM"
            return p.stdout.decode("utf-8","replace")
        for mode,screen in [(2,"launcher-new-world"),(3,"launcher-coop"),(4,"launcher-direct")]:
            run(launcher,["--menu-test",binary,"1",mode],screen)
        assert len({sha(output/(name+".bmp")) for name in ["launcher-new-world","launcher-coop","launcher-direct"]})==3
        assert not [p for p in home.rglob("*") if p.is_file()], "menus wrote data"
        source=root/"source.vfs"
        assert "Native SDL smoke OK" in run(binary,["--smoke",source])
        orig=sha(source)
        worlds=root/"тестовые миры";worlds.mkdir();world=worlds/"мир с пробелами.vfs";shutil.copyfile(source,world)
        pair=pathlib.Path(str(source)+".vfbase")
        if pair.exists(): shutil.copyfile(pair,pathlib.Path(str(world)+".vfbase"))
        settings=home/"data"/"Voxel Frontier"/"Launcher"
        settings.mkdir(parents=True,exist_ok=True)
        (settings/"launcher.conf").write_text(f"0={binary}\n1={worlds}\nmenu=1\n",encoding="utf-8")
        # Calls actual click() twice: choose the lone world, then press Play.
        run(launcher,["--ui-test"],"launcher-play-world")
        assert sha(source)==orig
        print("Launcher 1.0: 3 real menu flags and actual Play click -> Rust SDL game -> normal quit 0; original fixture unchanged")
    print("No real user saves/profiles/rooms touched; temp test data removed.")
if __name__=="__main__": main()
