import json, socket, subprocess, sys, tempfile, time
from pathlib import Path
from urllib.request import Request, urlopen
engine, driver = map(lambda p: str(Path(p).resolve()),sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='vf-roster-') as tmp:
    with socket.socket() as s:
        s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
    url=f'http://127.0.0.1:{port}'
    def request(path,body=None):
        data=None if body is None else json.dumps(body).encode()
        with urlopen(Request(url+path,data=data,headers={'Content-Type':'application/json'}),timeout=3) as response:
            return json.load(response)
    with open(Path(tmp)/'host.log','w+') as log:
        p=subprocess.Popen([engine,'-open=false','-addr',f'127.0.0.1:{port}'],cwd=tmp,stdout=log,stderr=log)
        try:
            for _ in range(100):
                try: request('/api/catalog'); break
                except OSError: time.sleep(.1)
            else: raise RuntimeError('host failed')
            other=request('/api/join',{'name':'OtherRosterQA'})
            assert other.get('token')
            subprocess.run([driver,url],check=True,timeout=40)
        finally:
            p.terminate()
            try: p.wait(timeout=5)
            except subprocess.TimeoutExpired: p.kill(); p.wait()
