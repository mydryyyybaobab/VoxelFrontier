"""Isolated real relay process restart; the elected Go host stays untouched."""
from base64 import b64decode
from contextlib import ExitStack
import json
import os
import re
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
from time import monotonic, sleep
from urllib.error import HTTPError
from urllib.request import Request, urlopen

binary=Path(sys.argv[1]).resolve()
admin="qa-only-local-worker"

def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1',0))
        return s.getsockname()[1]

def call(url,path,body=None,token=None):
    heads={'Content-Type':'application/json'}
    if token: heads['Authorization']='Bearer '+token
    with urlopen(Request(url+path,data=None if body is None else json.dumps(body).encode(),
                         headers=heads),timeout=3) as r:
        return json.load(r)

def wait(fn,deadline=24):
    until=monotonic()+deadline
    while monotonic()<until:
        try:
            result=fn()
            if result: return result
        except OSError:
            pass
        sleep(.1)
    raise AssertionError('Timeout in local relay restart gate')

def stop(p):
    if p.poll() is not None:return
    p.terminate()
    try:p.wait(8)
    except subprocess.TimeoutExpired:p.kill();p.wait()

def edit_marker(host,token,material,y):
    text=f'/setblock 2 {y} 2 {material}'
    call(host,'/api/message',{'token':token,'admin':admin,'text':text})

def tick(origin,token):
    return call(origin,'/api/tick',{'token':token,'input':{},'since':0})

def voxel(origin,token,y):
    chunk=call(origin,'/api/chunk?x=0&z=0',token=token)
    return b64decode(chunk['data'])[(y*16+2)*16+2]

with tempfile.TemporaryDirectory(prefix='mixed-relay-restart-') as tmp,ExitStack() as stack:
    root=Path(tmp)
    savedir=root/'host'
    savedir.mkdir()
    room=root/'room'
    subprocess.run([binary,'-peer-init',room],cwd=root,check=True,stdout=subprocess.DEVNULL)
    invite=(room/'guest.code').read_text().strip()
    relay_port,direct_port=free_port(),free_port()
    relay=f'http://127.0.0.1:{relay_port}'
    direct=f'http://127.0.0.1:{direct_port}'
    def launch(where,label,args):
        out=stack.enter_context((root/(label+'.log')).open('w+'))
        proc=subprocess.Popen([binary,*args],cwd=where,stdout=out,stderr=out,
                              env={**os.environ,'VOXEL_ADMIN_TOKEN':admin})
        stack.callback(stop,proc)
        return proc
    def start_relay(label):
        return launch(root,label,['-peer-serve','-peer-room',room,'-addr',f'127.0.0.1:{relay_port}',
                                  '-peer-election','1s','-open=false'])
    before=start_relay('relay-before')
    wait(lambda:call(relay,'/healthz'))
    worker=launch(savedir,'host',['-peer-client','-peer-relay',relay,'-peer-key-file',room/'host.key',
                                   '-peer-local','-peer-local-port',str(direct_port),'-open=false'])
    wait(lambda:call(relay,'/api/relay').get('phase')=='online')
    wait(lambda:call(direct,'/api/coop').get('direct'))
    token=call(relay,'/api/join',{'name':'GuestQA','invite':invite})['token']
    edit_marker(direct,token,'glass',54)
    call(direct,'/api/message',{'token':token,'admin':admin,'text':'/give torch 3'})
    assert voxel(relay,token,54)==28
    assert any(s and s.get('id')=='torch' and s.get('n')==3 for s in tick(relay,token)['self']['bag'])
    # Poll the worker-only listener while relay is OFF, proving new live
    # state was never sent to the remote relay or read from a snapshot.
    stop(before)
    assert before.poll() is not None and worker.poll() is None
    edit_marker(direct,token,'cobble',55)
    assert voxel(direct,token,55)==8
    t=monotonic()
    after=start_relay('relay-after')
    assert after.pid!=before.pid and worker.poll() is None
    wait(lambda:call(relay,'/api/relay').get('phase')=='online')
    recovery_seconds=monotonic()-t
    resumed=call(relay,'/api/join',{'name':'GuestQA','invite':invite,'token':token,'resume':True})
    assert resumed['token']==token
    assert voxel(relay,token,54)==28 and voxel(relay,token,55)==8
    assert any(s and s.get('id')=='torch' and s.get('n')==3 for s in tick(relay,token)['self']['bag'])
    assert worker.poll() is None
    native_token=None
    if len(sys.argv)>2:
        driver=Path(sys.argv[2]).resolve()
        native=subprocess.Popen([driver,relay,invite],stdin=subprocess.PIPE,
                                 stdout=subprocess.PIPE,text=True,cwd=root)
        stack.callback(stop,native)
        assert native.stdout.readline().strip()=="ready"
        def ask(text):
            native.stdin.write(text+'\n');native.stdin.flush()
            return native.stdout.readline().strip()
        native_token=ask("fixture-token")
        assert len(native_token)==48 and native_token!=token
        def console(text):
            return call(direct,'/api/message',{'token':native_token,'admin':admin,'text':text})['result']
        def journal():
            return json.loads(ask("journal"))
        console('/give survey_compass')
        slot=wait(lambda:journal()['compass']+1)-1
        for count,kind in enumerate(('village','camp'),1):
            x,y,z=map(int,re.search(r'(-?\d+)\s+(-?\d+)\s+(-?\d+)',console('/locate '+kind)).groups())
            console(f'/tp {x+3.5} {y+3} {z+2.5}')
            assert ask(f'action 0 {slot}')=='ok'
            wait(lambda:journal()['count']==count)
        older=journal()['marks'][0]
        assert older.startswith('village:') and journal()['marks'][1].startswith('camp:')
        assert ask('action 15 0 '+older)=='ok'
        k,x,y,z=older.split(':')
        wait(lambda:(j:=journal())['kind']==1 and [j['x'],j['y'],j['z']]==[int(x),int(y),int(z)])
        assert not tick(relay,token)['self'].get('surveyLog')
        ask('quit')
        assert native.wait(6)==0
        print('Actual Go relay: Native discovered two sites by compass and selected older village ID; guest journal stayed separate.')
    stop(worker)
    saves=list(savedir.rglob('*.json'))
    assert len(saves)==1, 'worker rewrote a different save or did not persist'
    data=json.loads(saves[0].read_text())
    assert token in data['players']
    if native_token:
        assert len(data['players'][native_token]['surveyLog'])==2
    assert any(s and s.get('id')=='torch' and s.get('n')==3 for s in data['players'][token]['bag'])
    edits=data.get('world',{}).get('edits',[])
    assert any(e.get('x')==2 and e.get('z')==2 and e.get('y')==54 and e.get('block')==28 for e in edits)
    assert any(e.get('x')==2 and e.get('z')==2 and e.get('y')==55 and e.get('block')==8 for e in edits)
    print(f'Real relay replaced; same Go worker re-enrolled in {recovery_seconds:.2f}s. Same guest profile, inventory and both edits including offline edit preserved and saved.')
