"""Isolated exact-world SDL vs real browser WebGL: local origin only."""
import json
import math
import os
from pathlib import Path
import socket
import subprocess
import sys
import time
from urllib.request import urlopen

from PIL import Image, ImageChops, ImageStat
from playwright.sync_api import sync_playwright

src, binary, native, out = [Path(a).resolve() for a in sys.argv[1:]]
out.mkdir(parents=True, exist_ok=True)
meta = json.loads(subprocess.check_output([
    native, out / 'native-test-only.save', out / 'native-world.bmp', out / 'native-hud.bmp'
], env={**os.environ, 'SDL_VIDEODRIVER': 'dummy'}, text=True))
for name in ['world', 'hud']:
    Image.open(out / f'native-{name}.bmp').save(out / f'native-{name}.png')
    (out / f'native-{name}.bmp').unlink()
(out / 'native-test-only.save').unlink()
with socket.socket() as sock:
    sock.bind(('127.0.0.1', 0))
    port = sock.getsockname()[1]
url = f'http://127.0.0.1:{port}'
app = (src / 'web/app.js').read_text()
def hook(old, new):
    global app
    assert app.count(old) == 1, old
    app = app.replace(old, new)
# Only camera, test clock, weather and transient actors/drops are pinned.
# Server generation, chunk streaming, joining, WebGL shaders, textures, sky,
# DOM, CSS and ordinary HUD composition are unchanged.
hook("const depths=state.biome==='depths',weather=worldWeather(state.weather,state.biome),overcast=weather.overcast;",
     """if(window.__vfCompare?.fixed){
 const q=window.__vfCompare.fixed;
 cam={x:q.x,y:q.y,z:q.z,eye:1.62,bob:0,yaw:q.yaw,pitch:q.pitch};
 state.time=q.time;state.weather='clear';yaw=q.yaw;pitch=q.pitch;renderHud();}
 const depths=state.biome==='depths',weather=worldWeather(state.weather,state.biome),overcast=weather.overcast;""")
hook("renderer.draw(cam,day,fog,settings.lowMemory===true",
     """if(window.__vfCompare){
 window.__vfCompare.read={auth:{...me.pos},cam:{...cam},mode:renderer.mode,chunks:chunks.size,
 weather:state.weather,biome:state.biome,time:state.time,screen};
 settings.raining=false;settings.snowing=false;
 }
 renderer.draw(cam,day,fog,settings.lowMemory===true""")
hook("entities,state.drops,me.target,settings,ms/1000);",
     "window.__vfCompare?[]:entities,window.__vfCompare?[]:state.drops,window.__vfCompare?null:me.target,settings,ms/1000);")
work = out / 'isolated-server'
work.mkdir()
with (out / 'server.log').open('w') as log:
    proc = subprocess.Popen([binary, '-addr', f'127.0.0.1:{port}', '-open=false'],
                            cwd=work, stdout=log, stderr=log)
    try:
        for i in range(200):
            try:
                with urlopen(url+'/api/catalog', timeout=.5) as q:
                    if q.status == 200:
                        break
            except OSError:
                time.sleep(.1)
        else:
            raise RuntimeError('Go startup timed out')
        with sync_playwright() as pw:
            browser = pw.chromium.launch(executable_path=os.environ.get('CHROMIUM','/usr/bin/chromium'), headless=True,
                                         args=['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--no-sandbox'])
            page = browser.new_page(viewport={'width':meta['width'],'height':meta['height']},
                                    device_scale_factor=1,reduced_motion='reduce')
            err = []
            page.on('pageerror', lambda e:err.append(str(e)))
            def route(r):
                if r.request.url == url+'/app.js':
                    r.fulfill(status=200, content_type='text/javascript', body=app)
                elif r.request.url.startswith(url+'/'):
                    r.continue_()
                else:
                    r.abort()
            page.route('**/*', route)
            page.add_init_script('window.__vfCompare={};')
            page.goto(url)
            page.locator('#play').click()
            page.locator('#name').fill('VisualQA')
            page.locator('#soloSeed').fill('184763')
            page.locator('#enter').click()
            if page.locator('#resume').is_visible():
                page.locator('#resume').click()
            page.wait_for_function('window.__vfCompare.read?.chunks >= 49',timeout=25000)
            observed = page.evaluate('window.__vfCompare.read')
            orig = observed['auth']
            assert abs(orig['x']-meta['x'])<1e-8 and abs(orig['z']-meta['z'])<1e-8, (orig,meta)
            assert abs(orig['y']-meta['y'])<.1, (orig,meta)
            page.evaluate('(m)=>{window.__vfCompare.fixed=m}',meta)
            page.wait_for_function('window.__vfCompare.read?.time===150')
            observed = page.evaluate('window.__vfCompare.read')
            observed['initial_authority'] = orig
            gl = page.locator('#world').evaluate("c=>{const g=c.getContext('webgl2');return !!g&&g.getParameter(g.VERSION)}")
            assert gl, 'Not the standard WebGL renderer'
            page.screenshot(path=out/'web-hud.png')
            page.add_style_tag(content='#hud,#hand,#cross,#crosshair,#interactHint,#objective,#toast,#chatPanel { visibility:hidden!important; }')
            page.screenshot(path=out/'web-world.png')
            browser.close()
            assert not err, err
    finally:
        proc.terminate()
        proc.wait(timeout=10)
meta['web']=observed
meta['web_gl']=gl
for view in ['world','hud']:
    a=Image.open(out/f'web-{view}.png').convert('RGB')
    b=Image.open(out/f'native-{view}.png').convert('RGB')
    diff=ImageChops.difference(a,b)
    stats=ImageStat.Stat(diff)
    meta[view]={'mean_channel_error':sum(stats.mean)/3,'rms':math.sqrt(sum(x*x for x in stats.rms)/3),
                'exact_pixels':sum(v==(0,0,0) for v in (diff.get_flattened_data() if hasattr(diff,'get_flattened_data') else diff.getdata())),'pixel_count':a.width*a.height}
    sheet=Image.new('RGB',(a.width*2,a.height))
    sheet.paste(a,(0,0));sheet.paste(b,(a.width,0));sheet.save(out/f'paired-{view}.png')
    diff.save(out/f'diff-{view}.png')
(out/'measurements.json').write_text(json.dumps(meta,indent=2))
print(json.dumps(meta,indent=2))
