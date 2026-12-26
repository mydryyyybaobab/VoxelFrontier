"""Actual WebGL2 browser + C transport against one isolated local Go world."""
from base64 import b64decode
from contextlib import ExitStack
from http.client import HTTPConnection
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
import re
from pathlib import Path
import socket
import statistics
import subprocess
import sys
import tempfile
from threading import Lock, Thread
from time import monotonic, sleep
from urllib.request import Request, urlopen

from playwright.sync_api import sync_playwright

src, engine, driver = [Path(p).resolve() for p in sys.argv[1:]]
admin = 'mixed-transport-temporary-test'
delay_paths = {'/api/join','/api/tick','/api/input','/api/message','/api/action','/api/chunk'}
one_way = .72
stats = {'tokens':{},'resumed':{},'inject':False,'injected':False,
         'rtt':[],'states':{},'threads':0}
lock = Lock()

def port():
    with socket.socket() as s:
        s.bind(('127.0.0.1',0))
        return s.getsockname()[1]

def wait(fn, timeout=12):
    end = monotonic()+timeout
    while monotonic()<end:
        if result := fn():
            return result
        sleep(.075)
    raise AssertionError('Timed out: '+str(fn))

go_port = port()
base = f'http://127.0.0.1:{go_port}'

def direct(path, body=None):
    headers = {'Content-Type':'application/json'}
    with urlopen(Request(base+path, data=None if body is None else json.dumps(body).encode(),
                         headers=headers), timeout=5) as r:
        return json.load(r)

class Proxy(BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(self,*args):
        pass
    def do_GET(self):
        self.proxy()
    def do_POST(self):
        self.proxy()
    def proxy(self):
        start=monotonic()
        path=self.path.split('?')[0]
        lag=path in delay_paths
        body=self.rfile.read(int(self.headers.get('Content-Length',0)))
        parsed=json.loads(body) if body and path in delay_paths else {}
        token=parsed.get('token')
        if lag:
            sleep(one_way)
        with lock:
            inject=path=='/api/tick' and stats['inject'] and token==stats['tokens'].get('NativeQA')
            if inject:
                stats['inject']=False
                stats['injected']=True
        if inject:
            code=401;payload=b'{"error":"temporary local injected 401"}';heads={'Content-Type':'application/json'}
        else:
            host=HTTPConnection('127.0.0.1',go_port,timeout=6)
            try:
                accept={}
                for h in ('Content-Type','Authorization','Origin','Cookie','Host'):
                    if v:=self.headers.get(h):
                        accept[h]=v
                host.request(self.command,self.path,body or None,accept)
                r=host.getresponse()
                code=r.status;payload=r.read();heads=dict(r.getheaders())
            finally:
                host.close()
        if code==200 and path in ('/api/join','/api/tick'):
            reply=json.loads(payload)
            with lock:
                if path=='/api/join':
                    name=parsed['name']
                    if parsed.get('resume'):
                        stats['resumed'][name]=token==reply['token']==stats['tokens'].get(name)
                    else:
                        stats['tokens'][name]=reply['token']
                elif token in stats['tokens'].values():
                    stats['states'][token]=reply
        if lag:
            sleep(one_way)
        if path=='/api/tick' and code==200:
            with lock:
                stats['rtt'].append((monotonic()-start)*1000)
        self.send_response(code)
        for h,v in heads.items():
            if h.lower() in ('content-type','content-encoding','set-cookie'):
                self.send_header(h,v)
        self.send_header('Content-Length',str(len(payload)))
        self.send_header('Connection','close')
        self.end_headers()
        try:
            self.wfile.write(payload)
        except (BrokenPipeError,ConnectionResetError):
            pass

def stop(proc):
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(10)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()

def player(name):
    with lock:
        tok=stats['tokens'].get(name)
        return stats['states'].get(tok,{}).get('self',{})

def command(name,text):
    with lock:
        tok=stats['tokens'][name]
    return direct('/api/message',{'token':tok,'admin':admin,'text':text})

def block(x,y,z):
    data=b64decode(direct(f'/api/chunk?x={x//16}&z={z//16}')['data'])
    return data[(y*16+z%16)*16+x%16]

def line(proc,text):
    proc.stdin.write(text+'\n');proc.stdin.flush()
    return proc.stdout.readline().rstrip('\n')

with tempfile.TemporaryDirectory(prefix='mixed-world-') as tmp, ExitStack() as stack:
    log=stack.enter_context((Path(tmp)/'go.log').open('w+'))
    env={**os.environ,'VOXEL_ADMIN_TOKEN':admin}
    go=subprocess.Popen([engine,'-open=false','-addr',f'127.0.0.1:{go_port}'],
                         cwd=tmp,env=env,stdout=log,stderr=log)
    stack.callback(stop,go)
    for _ in range(100):
        try:
            direct('/api/catalog')
            break
        except OSError:
            sleep(.08)
    else:
        raise RuntimeError('Go server did not start')
    proxy=ThreadingHTTPServer(('127.0.0.1',0),Proxy)
    thread=Thread(target=proxy.serve_forever,daemon=True);thread.start()
    stack.callback(proxy.server_close);stack.callback(proxy.shutdown)
    url='http://127.0.0.1:'+str(proxy.server_port)
    c=subprocess.Popen([driver,url],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
    stack.callback(stop,c)
    assert c.stdout.readline().strip()=='ready'
    for x in range(-4,10):
        for z in range(-2,14):
            command('NativeQA',f'/setblock {x} 52 {z} cobble')
    command('NativeQA','/tp 0.5 53.01 2.5')
    command('NativeQA','/setblock 0 54 5 sand')
    command('NativeQA','/setblock 0 54 6 log')
    assert block(0,54,5)==6 and block(0,54,6)==4
    with sync_playwright() as pw:
        browser=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM','/usr/bin/chromium'),
          headless=True,args=['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--no-sandbox'])
        page=browser.new_page(viewport={'width':960,'height':540})
        errs=[]
        page.on('pageerror',lambda e:errs.append(str(e)))
        app=(src/'web/app.js').read_text()+"""
window.vfMixed = () => ({
  players: state?.players, pos: me?.pos, camera:{x:cam.x,y:cam.y,z:cam.z},
  block:(chunks.get('0,0')?.data[(54*16+5)*16]),
  second:(chunks.get('0,0')?.data[(54*16+6)*16]),
  door:[chunks.get('0,0')?.data[(53*16+5)*16+3], chunks.get('0,0')?.data[(54*16+5)*16+3]]
});
window.vfMixedUse = async (p,k) => { yaw=0; pitch=p; slot=k;return await action('use','',{from:k}); };
window.vfMixedPvp = async (enabled) => await action('pvp','',{enabled});
window.vfMixedStop = () => resetInput();
"""
        def route(r):
            if r.request.url==url+'/app.js':
                r.fulfill(status=200,content_type='text/javascript',body=app)
            elif r.request.url.startswith(url+'/'):
                r.continue_()
            else:
                r.abort()
        page.route('**/*',route)
        page.goto(url)
        page.locator('#playCoop').click()
        page.locator('#name').fill('WebQA')
        page.locator('#enter').click()
        page.wait_for_function("!document.querySelector('#hud').hidden || !document.querySelector('#pausePage').hidden || document.querySelector('#joinError').textContent.length",timeout=20000)
        assert not page.locator('#joinError').inner_text().strip(), page.locator('#joinError').inner_text()
        if page.locator('#resume').is_visible():
            page.locator('#resume').click()
        page.wait_for_function("!document.querySelector('#hud').hidden",timeout=8000)
        assert page.locator('#world').evaluate("c=>!!c.getContext('webgl2')")
        page.wait_for_function("window.vfMixed().players?.some(p=>p.name==='NativeQA') || window.vfMixed().pos",timeout=15000)
        command('WebQA','/tp 4.5 53.01 3.5')
        page.wait_for_function("window.vfMixed().players?.some(p=>p.name==='NativeQA') && window.vfMixed().block===6",timeout=25000)
        assert len(set(stats['tokens'].values()))==2
        assert wait(lambda:int(line(c,'chunk 0 54 5'))==6)
        observed=wait(lambda:(a:=json.loads(line(c,'state')))['ax']>4.3 and abs(a['ax']-4.5)<.2 and abs(a['az']-3.5)<.2 and a)
        page.keyboard.down('w')
        page.wait_for_timeout(1600)
        page.keyboard.up('w')
        def web_seen_in_c():
            a=json.loads(line(c,'state'))
            return a['ax']>-9000 and (a['ax']-observed['ax'])**2+(a['az']-observed['az'])**2>.36 and a
        moved_web=wait(web_seen_in_c,13)
        web_distance=((moved_web['ax']-observed['ax'])**2+(moved_web['az']-observed['az'])**2)**.5
        start=player('NativeQA')['pos']
        assert line(c,'input 1 0 0 0 0')=='ok'
        sleep(1.45)
        assert line(c,'input 0 0 0 0 0')=='ok'
        page.wait_for_function("(z)=>window.vfMixed().players?.some(p=>p.name==='NativeQA' && p.pos.z>z+.6)",arg=start['z'],timeout=15000)
        # The proxy's cached Native self snapshot can trail the viewer's
        # separate Web tick by a poll interval; require both to observe it.
        moved=wait(lambda:(pos:=player('NativeQA').get('pos',{})).get('z',-1e6)>start['z']+.6 and pos,8)
        # Do not reposition the fixture while an earlier held-motion sample
        # may still be in flight: first observe two authoritative stationary
        # snapshots after the explicit release.
        def native_still():
            with lock:
                snap=stats['states'].get(stats['tokens']['NativeQA'],{})
            inp=snap.get('self',{}).get('input',{})
            motion=snap.get('motion',{})
            if abs(inp.get('forward',99))<.01 and abs(inp.get('strafe',99))<.01 and abs(motion.get('vx',99))<.01 and abs(motion.get('vz',99))<.01:
                return snap
        settled=wait(native_still,15)
        wait(lambda:(second:=native_still()) and second.get('time',0)>settled.get('time',0)+.3 and abs(second['self']['pos']['z']-settled['self']['pos']['z'])<.1,15)
        command('NativeQA','/tp 0.5 53.01 2.5')
        try:
            wait(lambda:abs(player('NativeQA').get('pos',{}).get('z',100)-2.5)<.15)
        except AssertionError:
            print('Native fixture reposition:',player('NativeQA').get('pos'),player('NativeQA').get('input'))
            raise
        assert line(c,'input 0 0 0 0 1')=='ok'
        wait(lambda:block(0,54,5)==0)
        assert line(c,'input 0 0 0 0 0')=='ok'
        page.wait_for_function("window.vfMixed().block===0 && window.vfMixed().second===4",timeout=16000)
        wait(lambda:int(line(c,'chunk 0 54 5'))==0)
        sleep(2.2)
        assert block(0,54,6)==4, 'second block removed after release'
        wait(lambda:player('NativeQA').get('input',{}).get('attack') is False and not (player('NativeQA').get('target') or {}).get('progress'),8)
        with lock:
            original=stats['tokens']['NativeQA']
            stats['inject']=True
        wait(lambda:stats['resumed'].get('NativeQA'),18)
        assert wait(lambda:line(c,'event')=='Соединение восстановлено',12)
        assert stats['tokens']['NativeQA']==original and stats['injected']
        assert wait(lambda:int(line(c,'chunk 0 54 5'))==0,12)
        assert block(0,54,6)==4, 'stale mining resumed'
        page.wait_for_function("window.vfMixed().players?.some(p=>p.name==='NativeQA')",timeout=15000)
        if os.environ.get('VF_MIXED_EXTENDED'):
            def native_action(kind,slot=0,item=''):
                assert line(c,f'action {kind} {slot} {item}')=='ok'
            def slot_for(name,item):
                return wait(lambda: next((i+1 for i,s in enumerate(player(name).get('bag',[])[:9]) if s.get('id')==item),0))-1
            def go_tp(name,x,y,z):
                command(name,f'/tp {x} {y} {z}')
                wait(lambda: abs(player(name).get('pos',{}).get('z',1e7)-z)<.2 and
                             abs(player(name).get('pos',{}).get('x',1e7)-x)<.2)
            # Native places the door as an item; the browser then toggles it
            # through its own action pipeline. Both observe both panel halves.
            go_tp('NativeQA',3.5,53.01,2.5)
            command('NativeQA','/give door')
            door=slot_for('NativeQA','door')
            assert line(c,'input 0 0 0 -.52 0')=='ok'
            native_action(0,door)
            wait(lambda: block(3,53,5)==46 and block(3,54,5)==50)
            page.wait_for_function("JSON.stringify(window.vfMixed().door)==='[46,50]'",timeout=16000)
            go_tp('NativeQA',1.5,53.01,2.5)
            page.evaluate('window.vfMixedStop()')
            command('WebQA','/tp 3.5 53.01 2.5')
            try:
                page.wait_for_function("Math.abs(window.vfMixed().pos?.z-2.5)<.35 && Math.abs(window.vfMixed().pos?.x-3.5)<.35",timeout=18000)
            except Exception:
                print('Door web setup position:', page.evaluate("window.vfMixed().pos"),player('WebQA').get('pos'))
                raise
            assert page.evaluate("window.vfMixedUse(0,0)") is not None
            wait(lambda: block(3,53,5)==48 and block(3,54,5)==52)
            page.wait_for_function("JSON.stringify(window.vfMixed().door)==='[48,52]'",timeout=16000)
            wait(lambda: int(line(c,'chunk 3 54 5'))==52)
            assert json.loads(line(c,'journal'))['players']==2
            native_action(23,1)
            wait(lambda: json.loads(line(c,'journal'))['pvp']==1)
            assert page.evaluate('window.vfMixedPvp(true)') is not None
            wait(lambda: player('WebQA').get('pvp') is True)
            native_action(23)
            wait(lambda: json.loads(line(c,'journal'))['pvp']==0)
            # Real discovered sites, not injected journal data. Use the compass
            # once beside each landmark; route to the older recorded ID later.
            command('NativeQA','/give survey_compass')
            compass=slot_for('NativeQA','survey_compass')
            for n,kind in enumerate(('village','camp'),1):
                matches=re.search(r'(-?\d+)\s+(-?\d+)\s+(-?\d+)',command('NativeQA','/locate '+kind)['result'])
                assert matches
                x,y,z=map(int,matches.groups())
                go_tp('NativeQA',x+3.5,y+3,z+2.5)
                native_action(0,compass)
                wait(lambda: json.loads(line(c,'journal'))['count']==n,20)
            journal=json.loads(line(c,'journal'))
            older=journal['marks'][0]
            assert older.startswith('village:') and journal['marks'][1].startswith('camp:')
            native_action(15,0,older)
            k,x,y,z=older.split(':')
            wait(lambda:(j:=json.loads(line(c,'journal')))['kind']==1 and [j['x'],j['y'],j['z']]==[int(x),int(y),int(z)],18)
            assert len(player('NativeQA')['surveyLog'])==2
            assert len(player('WebQA').get('surveyLog',[]))==0
            print('Extended: native placed both door halves; WebGL opened them; both saw update. Roster=2, both PvP flags opt-in and native opt-out, two real Go discoveries; older native mark routed without affecting Web.')
        measured=statistics.median(stats['rtt'])
        assert 1400<=measured<=1550, measured
        assert not errs, errs
        print(f'WebGL2+C same isolated Go world, two profiles, median fixture tick RTT {measured:.0f} ms ({len(stats["rtt"])} samples).')
        print(f'Native advanced {moved["z"]-start["z"]:.2f} blocks seen by WebGL; web moved {web_distance:.2f} blocks seen by native. Sand mined and propagated to both clients; next log survived release and profile resume.')
        line(c,'quit')
