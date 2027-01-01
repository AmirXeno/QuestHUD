import engine
from engine import env,home,EXE,sp
import json,sqlite3,time,sys,zipfile
if '--package' in sys.argv:
 package=home/'bundle'
 with zipfile.ZipFile(EXE.parents[1]/'QuestHUD-Blood-win-x64.zip') as z:
  assert z.testzip() is None
  z.extractall(package)
 EXE=package/'QuestHUD-Blood.exe'
 print('Running extracted ZIP')
ui=(EXE.parent/'ui/index.html').read_text(encoding='utf8')
assert '<title>QuestHUD Blood</title>' in ui and 'Blood Preview' not in ui and 'QuestHUD Next' not in ui
# A due review reminder can commit prefs:reviewClock between two of the
# 84 revision-checked appearance updates. Isolate the appearance fixture.
engine.EXE=EXE
engine.start()
try:
 engine.put('prefs:general',notifications=False)
finally:
 engine.stop()
# Include hidden, completed, Inbox and other-board rows in the same fixture.
fixtures = {
 'prefs:lab': {'checkCounts': True},
 'board:work': {'title': 'Work', 'columns': ['Queued', 'Closed']},
 't:alpha': {'title': 'Alpha', 'board': 'main', 'column': 'Ready'},
 't:beta': {'title': 'Beta', 'board': 'main', 'column': 'Ready', 'done': 123},
 't:capture': {'title': 'Capture', 'inbox': True, 'board': 'main', 'column': 'Ready'},
 't:work': {'title': 'Other board', 'board': 'work', 'column': 'Queued'},
 't:hidden': {'title': 'Hidden', 'board': 'main', 'column': 'Waiting', 'archived': True},
 't:old': {'title': 'Past', 'board': 'main', 'column': 'Ready', 'habit': True, 'occurrence': '2020-01-01'},
}
with sqlite3.connect(home/'questhud.sqlite') as db:
 db.executemany('INSERT INTO records VALUES(?,?)', ((k,json.dumps(v)) for k,v in fixtures.items()))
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
assert 'tray menu and placement' in (home/'ui.ok').read_text()
assert '0 received !counts-ok' in (home/'trace').read_text(encoding='utf8', errors='replace')
print('PASS sidebar, heading and lane counts, search, board switching and live edits')
