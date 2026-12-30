from engine import env,home,EXE,sp
import time,sys,zipfile
if '--package' in sys.argv:
 package=home/'bundle'
 with zipfile.ZipFile(EXE.parents[1]/'QuestHUD-Blood-win-x64.zip') as z:
  assert z.testzip() is None
  z.extractall(package)
 EXE=package/'QuestHUD-Blood.exe'
 print('Running extracted ZIP')
start=time.monotonic()
try:
 r=sp.run([EXE],env=env,timeout=20)
except sp.TimeoutExpired:
 print(home)
 if (home/'trace').exists():print((home/'trace').read_text()[:1200])
 raise
print('Preview smoke, seconds including shutdown',round(time.monotonic()-start,3))
for f in ['ui.error','error.txt']:
 if (home/f).exists():print((home/f).read_text(encoding='utf8'))
assert r.returncode==0 and (home/'ui.ok').exists(),(home,r.returncode)
print('PASS',(home/'ui.ok').read_text())
