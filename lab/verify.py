"""Verify the frozen report and optional real-time endurance result."""
from pathlib import Path
import csv,hashlib,json,sys,zipfile
root=Path(__file__).resolve().parents[1]
out=root/'artifacts'
def read(path):return json.loads(path.read_text(encoding='utf-8'))
r=read(out/'results/summary.json')
for name,v in r['files'].items():
    assert hashlib.sha256((out/name).read_bytes()).hexdigest()==v['sha256'],name
assert len(r['checks'])==15
assert { (x['count'],x['years'],x['name']) for x in r['scale'] }=={
    (n,y,k) for k in r['ui'] for n in (100,1000,10000,50000) for y in (1,5)}
for row in r['scale']:
    assert [row[k]['n'] for k in ('read','write','load')]==[100,1000,3]
for k,v in r['ui'].items():
    assert v['cold']['n']==v['warm']['n']==3
    assert v['create']['n']==192 and v['sync']['n']==v['samples']['n']==600
    assert v['orphanCount']==0 and all(x['exit']==0 for x in v['run'])
with zipfile.ZipFile(out/'results.zip') as archive:
    assert archive.testzip() is None
    for name in archive.namelist():assert archive.read(name)==(out/'results'/name).read_bytes()
with (out/'results/observations.csv').open(encoding='utf-8-sig',newline='') as h:
    observed=list(csv.DictReader(h))
    assert sum(o['metric']=='write' for o in observed)==24000
print('PASS: binaries, 15 test groups, 18 UI runs, 24 workloads, CSV and ZIP')
if '--soak' in sys.argv:
    state=read(out/'soak.json')
    samples=state['samples']
    gap=max((b['s']-a['s'] for a,b in zip(samples,samples[1:])),default=0)
    print(state['status'],state['seconds'],'seconds',len(samples),'samples','max gap',round(gap,2))
    for k in r['ui']:
        m=[v[k]['privateMiB'] for v in samples]
        print(k,'start, last, peak private MiB:',m[0],m[-1],max(m))
    if state['status']=='running':sys.exit(2)
    assert state['status']=='complete' and state['seconds']>=28800 and len(samples)>=480 and gap<=90
    print('PASS: eight-hour sampling continuity. Review trends separately.')
