from bench import *
import math,zipfile
from datetime import datetime
DATA=ROOT/'lab'/'report'
DATA.mkdir(exist_ok=True)
def read(k):return json.loads((OUT/(k+'.json')).read_text(encoding='utf-8'))
def pct(values,p):
    return round(sorted(values)[math.ceil(len(values)*p/100)-1],4)
def stats(values):
    return {'p50':round(statistics.median(values),4),'p95':pct(values,95),'p99':pct(values,99),'n':len(values)}
def seconds(name):return float((OUT/(name+'-seconds.txt')).read_text().strip())
def size(name):return (OUT/name).stat().st_size
def loc(*files):return sum(sum(bool(l.strip()) for l in (ROOT/f).read_text(encoding='utf-8').splitlines()) for f in files)
def build():
    ui,sc,checks=read('ui'),read('scale'),read('checks')
    assert len(ui)==18 and len(sc)==24 and len(checks)==15
    meta={'date':datetime.now().astimezone().isoformat(),'platform':platform.platform(),'cpus':psutil.cpu_count(),
          'ramGiB':round(psutil.virtual_memory().total/2**30,1),'commit':'5022ad5','ui':{},'scale':[],'checks':checks,'files':{},
          'loc':{f:loc(f) for f in ['lab/blood/core.blood','lab/blood/main.blood','lab/blood/io.c','lab/native/webview.cpp','src-tauri/lab.rs','lab/ui/Lab.svelte']}}
    packages={'rust':['reference.exe'],'tauri':['sidecar.exe','core.exe'],'native':['core.exe','qh-webview.dll','ui/index.html']}
    for f in sum(packages.values(),[]):
        meta['files'][f]={'bytes':size(f),'sha256':hashlib.sha256((OUT/f).read_bytes()).hexdigest()}
    for name in APPS:
        rows=[r for r in ui if r['name']==name]
        assert len(rows)==6 and all(not r['exit'] and r['ui']['rev']==r['ui']['widget'] for r in rows)
        m={k:stats([r[k] for r in rows if r.get(k) is not None]) for k in ['idleMiB','uniqueMiB','peakMiB','idleCPU','busyCPU','processes','startupCpuSeconds']}
        for warm in [False,True]:
            m['warm' if warm else 'cold']=stats([r['startup'] for r in rows if r['warm']==warm])
        for k in ('create','samples','sync'):m[k]=stats([v for r in rows for v in r['ui'][k]])
        m['bytes']=sum(size(f) for f in packages[name])
        m['exe']=size(APPS[name])
        m['seconds']=round(sum(seconds(f) for f in {'rust':['reference'],'tauri':['sidecar','blood'],'native':['blood','native']}[name]),3)
        m['orphanCount']=sum(len(r['orphans']) for r in rows)
        m['run']=[{k:v for k,v in r.items() if k not in ('profile','samples','ui','orphans')}|{'rev':r['ui']['rev'],'memory':[[round(t['s'],3),round(t['privateMiB'],2)] for t in r['samples']]} for r in rows]
        meta['ui'][name]=m
    for r in sc:
        meta['scale'].append({k:stats(v) if type(v)==list else round(v,4) if type(v)==float else v for k,v in r.items()})
    if (OUT/'installed.json').exists():
        meta['installed']={k:v for k,v in read('installed').items() if k!='raw'}
    raw=OUT/'results'
    raw.mkdir(exist_ok=True)
    (raw/'summary.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False),encoding='utf-8')
    for file in ['ui','scale','checks']+(['installed'] if 'installed' in meta else []):
        (raw/(file+'.json')).write_bytes((OUT/(file+'.json')).read_bytes())
    with open(raw/'observations.csv','w',encoding='utf-8-sig',newline='') as h:
        w=csv.writer(h);w.writerow(['host','round','warm','tasks','years','metric','index','value'])
        for r in ui:
            for k in ['startup','idleMiB','uniqueMiB','peakMiB','busyCPU','idleCPU','processes','samples','sync','create']:
                for i,v in enumerate(r['ui'].get(k,[r.get(k)])):
                    w.writerow([r['name'],r['round'],r['warm'],'','',k,i,v])
        for r in sc:
            for k in ['load','read','write','throughput','privateMiB','reopen']:
                for i,v in enumerate(r[k] if type(r[k])==list else [r[k]]):
                    w.writerow([r['name'],'','',r['count'],r['years'],k,i,v])
    with zipfile.ZipFile(OUT/'results.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
        for p in raw.iterdir():z.write(p,p.name)
    view=(ROOT/'lab'/'dashboard.html').read_text(encoding='utf-8')
    (DATA/'index.html').write_text(view.replace('/*RESULTS*/',json.dumps(meta,ensure_ascii=False).replace('</','<\\/')),encoding='utf-8')
    for n,r in meta['ui'].items():
        print(n,{k:v['p50'] for k,v in r.items() if isinstance(v,dict)},'p95',r['samples']['p95'],r['sync']['p95'],r['orphanCount'])
    for r in meta['scale'][-3:]:print(r)
if __name__=='__main__':build()
