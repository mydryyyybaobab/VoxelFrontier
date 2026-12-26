"""Explicit same-device Go peer, exact fixed port, no public-site requests."""
import json, os, socket, subprocess, sys, tempfile, time
from pathlib import Path
from threading import Thread
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.request import urlopen
go,driver=map(lambda x:str(Path(x).resolve(strict=True)),sys.argv[1:3])
def assert_port_free():
    with socket.socket() as s:
        s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
        s.bind(('127.0.0.1',8081))
assert_port_free()  # If something else owns it, do nothing.
with tempfile.TemporaryDirectory(prefix='vf-direct-') as temp:
    root=Path(temp)
    with socket.socket() as s:
        s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
    origin=f'http://127.0.0.1:{port}'
    hostpath=root/'host';hostpath.mkdir()
    env=dict(os.environ,NO_PROXY='127.0.0.1',no_proxy='127.0.0.1')
    procs=[]
    def run(args,cwd):
        p=subprocess.Popen(args,cwd=cwd,env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);procs.append(p)
    def await_json(url,condition):
        until=time.monotonic()+35
        while time.monotonic()<until:
            try:
                with urlopen(url,timeout=1) as r:
                    if condition(json.load(r)):return
            except OSError: pass
            time.sleep(.15)
        raise RuntimeError('fixture service unavailable')
    try:
        run([go,'-peer-serve','-peer-room','./room','-addr',f'127.0.0.1:{port}','-peer-election','1s','-open=false'],root)
        await_json(origin+'/api/relay',lambda x:x['phase']=='electing')
        run([go,'-peer-client','-peer-relay',origin,'-peer-key-file',str(root/'room/host.key'),'-peer-local','-peer-local-port','8081','-open=false'],hostpath)
        await_json('http://127.0.0.1:8081/api/coop',lambda x:x.get('direct') is True and x.get('requiresInvite') is False)
        poisoned=dict(env,HTTP_PROXY='http://127.0.0.1:9',http_proxy='http://127.0.0.1:9',NO_PROXY='',no_proxy='')
        subprocess.run([driver],cwd=root,env=poisoned,check=True,timeout=55)
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
                try:p.wait(6)
                except subprocess.TimeoutExpired:p.kill();p.wait()
    class NonDirect(BaseHTTPRequestHandler):
        count=0;metadata=b'';redirect=False
        def log_message(self,*args):pass
        def do_GET(self):
            if self.redirect:self.send_response(302);self.send_header('Location','/unexpected');self.end_headers();return
            self.send_response(200);self.send_header('Content-Type','application/json');self.end_headers();self.wfile.write(self.metadata)
        def do_POST(self):
            NonDirect.count+=1;self.send_response(400);self.end_headers()
    class Server(HTTPServer):allow_reuse_address=True
    assert_port_free()
    http=Server(('127.0.0.1',8081),NonDirect);thread=Thread(target=http.serve_forever,daemon=True);thread.start()
    try:
        bad=[b'{"enabled":true,"direct":false,"requiresInvite":false}',b'{"enabled":true,"direct":true,"requiresInvite":true}',b'{"enabled":true,"direct":true}',b'{"enabled":true,"direct":"true","requiresInvite":false}',b'{"enabled":true,"direct":true,"direct":false,"requiresInvite":false}',b'{"enabled":true,"direct":true,"\\u0064irect":false,"requiresInvite":false}']
        for data in bad:
            NonDirect.metadata=data;NonDirect.redirect=False
            subprocess.run([driver,'bad'],cwd=root,env=env,check=True,timeout=20)
        NonDirect.redirect=True;subprocess.run([driver,'bad'],cwd=root,env=env,check=True,timeout=20)
        assert NonDirect.count==0
    finally:
        http.shutdown();http.server_close();thread.join()
print('Real fixed loopback host: initial join, same profile resume and proxy bypass. Non-direct, malformed, duplicate/escaped metadata and redirects: zero credential POSTs.')
