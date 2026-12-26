"""Disposable Go relay and host. Run with a trusted, already-built Go reference."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
from urllib.request import urlopen

qa = Path(__file__).resolve().parent
go = Path(sys.argv[1]).resolve(strict=True)
with tempfile.TemporaryDirectory(prefix="vf-connect-") as td:
    tmp = Path(td)
    probe = tmp / "probe"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I" + str(qa.parent), "-I" + str(qa.parent / "vendor/SDL2-2.30.12/include"),
                    str(qa / "coop-connect-test.c"), str(qa.parent / "net.c"),
                    "-lcurl", "-l:libSDL2-2.0.so.0", "-lm", "-o", probe], check=True)
    with socket.socket() as listen:
        listen.bind(("127.0.0.1", 0))
        listen_addr = f"127.0.0.1:{listen.getsockname()[1]}"
    origin = f"http://{listen_addr}"
    env = dict(os.environ, NO_PROXY="127.0.0.1", no_proxy="127.0.0.1")
    processes = []
    def start(args, cwd):
        p = subprocess.Popen(args, cwd=cwd, env=env, stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL)
        processes.append(p)
        return p
    def stop(p):
        if p.poll() is None:
            p.terminate()
            try:
                p.wait(6)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()
    def phase(expected):
        until = time.monotonic() + 34
        while time.monotonic() < until:
            try:
                with urlopen(origin + "/api/relay", timeout=1.5) as r:
                    if json.load(r)["phase"] == expected:
                        return
            except OSError:
                pass
            time.sleep(.15)
        raise RuntimeError("Relay did not reach " + expected)
    try:
        start([go, "-peer-serve", "-peer-room", "./room", "-addr", listen_addr,
               "-peer-election", "1s", "-open=false"], tmp)
        phase("electing")
        invite = (tmp / "room/guest.code").read_text().strip()
        host_dir = tmp / "host"
        host_dir.mkdir()
        host_cmd = [go, "-peer-client", "-peer-relay", origin, "-peer-key-file",
                    str(tmp / "room/host.key"), "-open=false"]
        c = subprocess.Popen([probe, origin, invite], cwd=tmp, env=env, text=True,
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        processes.append(c)
        assert c.stdout.readline().strip() == "waiting-ok"
        host = start(host_cmd, host_dir)
        phase("online")
        c.stdin.write("next\n"); c.stdin.flush()
        assert c.stdout.readline().strip() == "connected-ok"
        stop(host)
        phase("offline")
        c.stdin.write("next\n"); c.stdin.flush()
        assert c.stdout.readline().strip() == "offline-ok"
        start(host_cmd, host_dir)
        phase("online")
        c.stdin.write("next\n"); c.stdin.flush()
        assert c.stdout.readline().strip() == "same-profile-ok"
        assert c.wait(10) == 0
    finally:
        for p in reversed(processes):
            stop(p)
print("Pass: local Go relay phases, fixed Render invite validation, bad code refusal, host stop/restart, exact profile reuse.")
