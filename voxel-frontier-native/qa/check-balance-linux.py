#!/usr/bin/env python3
"""Exercise actual 1.3 SDL creation, persisted generator marker, legacy 1.2 and Launcher 1.1."""
from pathlib import Path
import hashlib, os, shutil, struct, subprocess, sys, tempfile

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def valid_bmp(p):
 b=p.read_bytes();assert b[:2]==b'BM' and len(set(b[54:]))>100,p
 assert struct.unpack_from('<ii',b,18)==(960,540),p

def main():
 if len(sys.argv)!=7:raise SystemExit('usage: check-balance-linux.py <1.3-game> <frozen-1.2-game> <create-shim.so> <quit-shim.so> <launcher-qa> <new-output-dir>')
 game,old,create,quit,launcher=[Path(x).resolve(strict=True) for x in sys.argv[1:6]]
 output=Path(sys.argv[6]).resolve();output.mkdir(exist_ok=False)
 with tempfile.TemporaryDirectory(prefix='vf13-balanced-',dir=output) as temp:
  root=Path(temp);home=root/'home';home.mkdir()
  worlds=home/'data'/'Voxel Frontier'/'Native Preview'
  env={'PATH':os.environ.get('PATH','/usr/bin:/bin'),'HOME':str(home),'XDG_DATA_HOME':str(home/'data'),'XDG_CONFIG_HOME':str(home/'config'),'XDG_CACHE_HOME':str(home/'cache'),'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'}
  def run(exe,args=(),extra=None,code=0):
   p=subprocess.run([exe,*map(str,args)],env={**env,**(extra or {})},cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
   assert p.returncode==code,(str(exe),args,p.returncode,p.stdout,p.stderr)
   return p.stdout.decode('utf-8','replace')
  def files():return {p for p in worlds.glob('frontier-c.txt*') if p.is_file() and not p.name.endswith('.vfbase')}
  def create_world(route,name,seed):
   previous=files();before={p:sha(p) for p in previous}
   menu=output/(name+'-menu.bmp');world=output/(name+'-world.bmp')
   run(game,['--new-world-menu'] if route=='direct' else [],{'LD_PRELOAD':str(create),'VF_QA_ROUTE':route,'VF_QA_SEED':seed,'VF_QA_MENU_FILE':str(menu),'VF_QA_WORLD_FILE':str(world)})
   new=files()-previous;assert len(new)==1,(route,new,files(),previous)
   created=new.pop();lines=created.read_bytes().splitlines();header=lines[0].split()
   assert header[0]==b'VF-C-10' and lines[1].split()[0]==b'2' and lines[2]==b'VGEN1 15',lines[:3]
   if seed:assert int(header[1])==int(seed),header
   assert all(sha(p)==digest for p,digest in before.items()),'new world changed earlier world'
   valid_bmp(menu);valid_bmp(world);assert sha(menu)!=sha(world)
   print(f'{route}: real Balance UI, saved distinct VF-C-10 / VGEN1 15, seed={header[1].decode()}')
   return created
  assert 'version=1.3' in run(game,['--frontend-info'])
  first=create_world('direct','balanced-direct','184763')
  second=create_world('title','balanced-title','184763')
  third=create_world('picker','balanced-picker','')
  assert first!=second!=third
  screenshot=output/'balanced-reopened.bmp';run(game,['--world',first],{'LD_PRELOAD':str(quit),'VF_QA_CAPTURE_FILE':str(screenshot)})
  assert first.read_bytes().splitlines()[2]==b'VGEN1 15';valid_bmp(screenshot)
  print('Balance actual reopen preserved VF-C-10 / VGEN1 15')
  incompatible=root/'balanced-old-client-copy.vfs';shutil.copyfile(first,incompatible);before=sha(incompatible)
  run(old,['--world',incompatible],code=1);assert sha(incompatible)==before
  print('Old Native 1.2 refused new V10 copy with no write')
  # A genuinely saved Gen14 world from the frozen 1.2 executable; reopen a copy only.
  original=root/'legacy-original.vfs';assert 'Native SDL smoke OK' in run(old,['--smoke-parity',original]);assert original.read_bytes().startswith(b'VF-C-8 ')
  original_sha=sha(original);copy=root/'legacy-copy.vfs';shutil.copyfile(original,copy)
  screenshot=output/'classic-12-reopened.bmp';run(game,['--world',copy],{'LD_PRELOAD':str(quit),'VF_QA_CAPTURE_FILE':str(screenshot)})
  assert copy.read_bytes().startswith(b'VF-C-8 ') and b'\nVGEN1 ' not in copy.read_bytes() and sha(original)==original_sha;valid_bmp(screenshot)
  print('Native 1.2 genuine VF-C-8 Gen14 reopened in 1.3 retaining format; source unchanged')
  # Launcher 1.1 actual list, backup and Play click, with both valid and malformed V10 fixtures.
  test_worlds=root/'launcher-worlds';test_worlds.mkdir();target=test_worlds/'баланс с пробелами.vfs';shutil.copyfile(first,target)
  target_sha=sha(target);v9=test_worlds/'old-import.vfs';v9.write_bytes(b'VF-C-9\nfixture\n');base=Path(str(v9)+'.vfbase');base.write_bytes(b'immutable paired V9 fixture')
  invalid=test_worlds/'malformed.vfs';invalid.write_bytes(target.read_bytes().replace(b'VGEN1 15\n',b'VGEN1 14\n',1)); future=test_worlds/'future.vfs';future.write_bytes(b'VF-C-11 184763\n2 0\nVGEN1 15\n')
  rows=run(launcher,['--list-test',test_worlds]);assert '10 184763 0 баланс с пробелами.vfs' in rows and '9 0 1 old-import.vfs' in rows and 'malformed' not in rows and 'future' not in rows,rows
  backups=root/'backup-destination';backups.mkdir()
  def backup(name,code=0):return Path(run(launcher,['--backup-test',test_worlds,backups,name],code=code).strip())
  a,b=backup(target.name),backup(target.name);assert a!=b and sha(a/target.name)==target_sha==sha(b/target.name)==sha(target)
  paired=backup(v9.name);assert (paired/v9.name).read_bytes()==v9.read_bytes() and (paired/base.name).read_bytes()==base.read_bytes();base.unlink();backup(v9.name,1);base.symlink_to(target);backup(v9.name,1);base.unlink()
  backup(invalid.name,1);backup(future.name,1)
  # Screenshot and Play route from real Launcher UI with only this world's valid entry.
  v9.unlink();invalid.unlink();future.unlink();conf=home/'data'/'Voxel Frontier'/'Launcher';conf.mkdir(parents=True,exist_ok=True)
  (conf/'launcher.conf').write_text(f'0={game}\n1={test_worlds}\n2={backups}\nmenu=1\n',encoding='utf-8')
  run(launcher,['--screenshot',output/'launcher-balanced-list.bmp'])
  screenshot=output/'launcher-balanced-play.bmp';run(launcher,['--ui-test'],{'LD_PRELOAD':str(quit),'VF_QA_CAPTURE_FILE':str(screenshot)})
  valid_bmp(screenshot);assert target.read_bytes().splitlines()[2]==b'VGEN1 15'
  print('Launcher 1.1 actual VF-C-10 list / two non-overwriting backups / V9 pair / malformed & future refusal / real Play click passed')
 print('All checks passed: temporary worlds/profiles removed, screenshots retained.')
if __name__=='__main__':main()
