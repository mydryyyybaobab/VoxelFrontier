"""Actual pinned WebGL2 versus native at controlled fixture scenes."""
import base64,json,math,os,socket,subprocess,sys,time
from pathlib import Path
from urllib.request import Request,urlopen
from PIL import Image,ImageChops,ImageStat
from playwright.sync_api import sync_playwright

src,engine,native,out=[Path(x).resolve() for x in sys.argv[1:]]
assert out.is_dir()
save=out/'synthetic-native-only.save'
edit_path=out/'synthetic-stage-edits.txt'
fixtures=[json.loads(l) for l in subprocess.check_output(
    [native,save,out,edit_path],text=True,env={**os.environ,'SDL_VIDEODRIVER':'dummy'}).splitlines()]
save.unlink()
for scene in fixtures:
    name=scene['name']
    Image.open(out/f'native-{name}.bmp').save(out/f'native-{name}.png')
    (out/f'native-{name}.bmp').unlink()
commands=['/setblock '+x for x in edit_path.read_text().splitlines()]
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
url=f'http://127.0.0.1:{port}'
admin="visual-suite-local-only"
def api(path,body=None):
    q=Request(url+path,data=None if body is None else json.dumps(body).encode(),
              headers={'Content-Type':'application/json'})
    with urlopen(q,timeout=5) as r:return json.load(r)

app=(src/'web/app.js').read_text()
def hook(old,new):
    global app
    assert app.count(old)==1,old
    app=app.replace(old,new)
hook("const depths=state.biome==='depths',weather=worldWeather(state.weather,state.biome),overcast=weather.overcast;",
"""if(window.__vfScenes?.pose){
const q=window.__vfScenes.pose;
cam={x:q.x,y:q.y,z:q.z,yaw:q.yaw,pitch:q.pitch,eye:1.62,bob:0};
yaw=q.yaw;pitch=q.pitch;state.time=q.time;state.weather=q.rain?'rain':'clear';
renderHud();
}
const depths=state.biome==='depths',weather=worldWeather(state.weather,state.biome),overcast=weather.overcast;""")
hook("renderer.draw(cam,day,fog,settings.lowMemory===true",
"""if(window.__vfScenes){
const q=window.__vfScenes;const radius=settings.lowMemory?1:settings.range;
let around=0;for(let j=-radius;j<=radius;j++)for(let i=-radius;i<=radius;i++)
 if(chunks.has((cc(cam.x)+i)+','+(cc(cam.z)+j)))around++;
q.seen={cam:{...cam},auth:{...me.pos},day,weather:state.weather,biome:state.biome,around,radius,screen,bag:me.bag};
}
renderer.draw(cam,day,fog,settings.lowMemory===true""")
hook("entities,state.drops,me.target,settings,ms/1000);",
     "window.__vfScenes?[]:entities,window.__vfScenes?[]:state.drops,window.__vfScenes?null:me.target,settings,ms/1000);")
app+="\nwindow.__vfScenesOpenBag=()=>{show('inventory');document.exitPointerLock?.();renderBag()};\n"

def prepare(page):
    errs=[]
    page.on('pageerror',lambda e:errs.append(str(e)))
    def route(r):
        if r.request.url==url+'/app.js':
            r.fulfill(status=200,content_type='text/javascript',body=app)
        elif r.request.url.startswith(url+'/'):
            r.continue_()
        else:r.abort()
    page.route('**/*',route)
    page.add_init_script("window.__vfScenes={};")
    page.goto(url)
    page.locator('#play').click()
    page.locator('#name').fill('VisualQA')
    page.locator('#soloSeed').fill('184763')
    page.locator('#enter').click()
    page.wait_for_function("!document.querySelector('#hud').hidden")
    if page.locator('#resume').is_visible():page.locator('#resume').click()
    page.wait_for_function("window.__vfScenes.seen?.screen==='game'")
    gl=page.locator('#world').evaluate("c=>{const g=c.getContext('webgl2');return !!g&&g.getParameter(g.VERSION)}")
    assert gl,'Not standard WebGL2'
    return errs

host=out/'isolated-web-save'
host.mkdir()
stats=[]
with (out/'server.log').open('w') as log:
    p=subprocess.Popen([engine,'-open=false','-addr',f'127.0.0.1:{port}'],
                       cwd=host,env={**os.environ,'VOXEL_ADMIN_TOKEN':admin},stdout=log,stderr=log)
    try:
        for i in range(120):
            try:
                api('/api/catalog');break
            except OSError:time.sleep(.1)
        else:raise RuntimeError('Local Go fixture did not start')
        with sync_playwright() as pw:
            browser=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM','/usr/bin/chromium'),
              headless=True,args=['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--no-sandbox'])
            page=browser.new_page(viewport={'width':960,'height':540},device_scale_factor=1,reduced_motion='reduce')
            errs=prepare(page)
            token=page.evaluate("localStorage.getItem('frontier-solo-token')")
            assert token
            def admin_cmd(text):
                return api('/api/message',{'token':token,'admin':admin,'text':text})
            for edit in commands:admin_cmd(edit)
            for q in fixtures:
                name=q['name']
                if name=='lantern-cave':
                    for item in ['iron_pick 1','spruce_log 18','bread 3','expedition_lantern 1']:admin_cmd('/give '+item)
                    page.keyboard.press('4')
                    page.wait_for_function("window.__vfScenes.seen?.bag?.[3]?.id==='expedition_lantern'")
                admin_cmd(f"/tp {q['x']} {q['y']} {q['z']}")
                page.evaluate('(m)=>window.__vfScenes.pose=m',q)
                page.wait_for_function("""q=>{const s=window.__vfScenes.seen;return s&&
                  Math.abs(s.auth.x-q.x)<.05&&Math.abs(s.auth.y-q.y)<.12&&Math.abs(s.auth.z-q.z)<.05&&
                  s.around===(2*s.radius+1)**2}""",arg=q,timeout=40000)
                if name=='inventory':
                    page.evaluate('window.__vfScenesOpenBag()')
                    page.locator('#inventory').wait_for(state='visible')
                page.screenshot(path=out/f'web-{name}.png')
                data=page.evaluate("window.__vfScenes.seen")
                q.update(authority=data['auth'], biome=data['biome'],web_weather=data['weather'],web_chunks=data['around'])
                a=Image.open(out/f'web-{name}.png').convert('RGB')
                b=Image.open(out/f'native-{name}.png').convert('RGB')
                pair=Image.new('RGB',(1920,540));pair.paste(a,(0,0));pair.paste(b,(960,0));pair.save(out/f'paired-{name}.png')
                q['rgb_rms']=math.sqrt(sum(v*v for v in ImageStat.Stat(ImageChops.difference(a,b)).rms)/3)
                stats.append(q)
            assert not errs, errs
            phone=browser.new_page(viewport={'width':844,'height':430},device_scale_factor=1,
                                   is_mobile=True,has_touch=True,reduced_motion='reduce')
            errs=prepare(phone)
            phone.locator('#touchControls').wait_for(state='visible')
            phone.wait_for_function("window.__vfScenes.seen?.around===9")
            boxes={}
            for control in ['touchHit','touchUse','touchJump','touchCrouch','touchRun','touchBag','touchChat','touchMenu','hotbar']:
                b=phone.locator('#'+control).bounding_box()
                assert b and b['x']>=0 and b['y']>=0 and b['x']+b['width']<=845 and b['y']+b['height']<=431,(control,b)
                boxes[control]=b
            phone.screenshot(path=out/'web-mobile-844x430.png')
            phone.locator('#touchBag').tap()
            phone.locator('#inventory').wait_for(state='visible')
            phone.screenshot(path=out/'web-mobile-inventory-844x430.png')
            assert not errs, errs
            stats.append({'name':'web-mobile-844x430','bounds':boxes,'render':'WebGL2 low-memory'})
            browser.close()
    finally:
        p.terminate();p.wait(10)
(out/'measurements.json').write_text(json.dumps(stats,indent=2))
print(json.dumps(stats,indent=2))
