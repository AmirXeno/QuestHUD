"""Only launches instrumented lab binaries on isolated synthetic profiles."""
from pathlib import Path
import os,sys,json,uuid,time,subprocess as sp,statistics,sqlite3,csv,ctypes,hashlib,platform
from ctypes import wintypes
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'artifacts'
sys.path.insert(0,str(OUT/'python'))
import psutil
APPS={'rust':'reference.exe','tauri':'sidecar.exe','native':'core.exe'}
def folder(tag):
    p=OUT/'runs'/(tag+'-'+uuid.uuid4().hex[:10])
    p.mkdir(parents=True)
    (p/'.questhud-lab').touch()
    return p
def launch(name,p,ui=False,bench=False):
    assert (p/'.questhud-lab').is_file() and p.resolve().parent==(OUT/'runs').resolve()
    env={k:v for k,v in os.environ.items() if not k.startswith(('QH_','QUESTHUD_','WEBVIEW2_'))}
    if ui and name=='native':env['QH_NATIVE']='1'
    if bench:env['QH_BENCH']='1'
    env['WEBVIEW2_USER_DATA_FOLDER']=str(p/'webview')
    return sp.Popen([str(OUT/APPS[name])]+([] if ui else ['--pipe']),cwd=p,env=env,
        stdin=sp.PIPE,stdout=sp.PIPE,stderr=open(p/'stderr.log','ab'),creationflags=sp.CREATE_NO_WINDOW)
def close_ui(proc):
    if proc.poll() is not None:return
    user=ctypes.windll.user32
    @ctypes.WINFUNCTYPE(wintypes.BOOL,wintypes.HWND,wintypes.LPARAM)
    def visit(h,data):
        n=wintypes.DWORD()
        user.GetWindowThreadProcessId(h,ctypes.byref(n))
        if n.value==proc.pid:
            s=ctypes.create_unicode_buffer(256)
            user.GetWindowTextW(h,s,256)
            if 'QuestHUD Lab' in s.value and 'main' in s.value:user.PostMessageW(h,16,0,0)
        return True
    user.EnumWindows(visit,0)
    try:proc.wait(6)
    except sp.TimeoutExpired:
        proc.kill();proc.wait()
        raise RuntimeError('lab did not exit gracefully')
def sample(proc):
    tree=[psutil.Process(proc.pid)]
    tree+=tree[0].children(recursive=True)
    ram=cpu=0; ids=[]
    for p in tree:
        try:
            with p.oneshot():
                ram+=p.memory_info().private
                t=p.cpu_times();cpu+=t.system+t.user
                ids.append((p.pid,p.name()))
        except psutil.NoSuchProcess:pass
    return {'privateMiB':ram/1048576,'seconds':cpu,'tree':ids}
def gui(name,p,warm=False,idle=3):
    for f in ('main.ready','widget.ready','metrics.json'):
        (p/f).unlink(missing_ok=True)
    t=time.perf_counter()
    proc=launch(name,p,True,True)
    result={'name':name,'warm':warm,'profile':p.name,'samples':[]}
    print('start',name,p.name,proc.pid,flush=True)
    try:
        until=t+35
        while time.perf_counter()<until:
            if proc.poll()!=None:raise RuntimeError('exit '+str(proc.returncode))
            if not 'startup' in result and all((p/x).exists() for x in ('main.ready','widget.ready')):
                result['startup']=(time.perf_counter()-t)*1000
            metrics=p/'metrics.json'
            if metrics.exists() and metrics.stat().st_size:
                try:result['ui']=json.loads(metrics.read_bytes())
                except (json.JSONDecodeError,PermissionError):continue
                break
            now=time.perf_counter()-t
            if not result['samples'] or now-result['samples'][-1]['s']>=.12:
                result['samples'].append({'s':now,**sample(proc)})
            time.sleep(.01)
        if 'ui' not in result or 'error' in result['ui']:
            raise RuntimeError(str(result.get('ui','timeout'))+' '+(p/'stderr.log').read_text(errors='replace')[-600:])
        t0=time.perf_counter()
        first=sample(proc)
        while time.perf_counter()-t0<idle:
            time.sleep(.25)
            result['samples'].append({'s':time.perf_counter()-t,**sample(proc)})
        end=sample(proc)
        result['idleMiB']=end['privateMiB']
        result['idleCPU']=(end['seconds']-first['seconds'])*100/(time.perf_counter()-t0)
        result['peakMiB']=max(x['privateMiB'] for x in result['samples'])
        result['busyCPU']=100*first['seconds']/(t0-t)
        result['processes']=len(end['tree'])
        try:
            result['uniqueMiB']=sum(psutil.Process(pid).memory_full_info().uss for pid,_ in end['tree'])/1048576
        except (psutil.Error,AttributeError):
            result['uniqueMiB']=None
        result['startupCpuSeconds']=first['seconds']
        assert result['ui']['widget']==result['ui']['rev']
        print(name,round(result['startup']),end['tree'],round(result['idleMiB']),result['ui']['rev'],flush=True)
    finally:
        close_ui(proc)
    time.sleep(.6)
    result['orphans']=[x for x in end['tree'] if psutil.pid_exists(x[0])]
    result['exit']=proc.returncode
    assert result['exit']==0 and result['ui']['rev']==(272 if warm else 136)
    with sqlite3.connect(p/'questhud.sqlite') as db:
        assert db.execute('pragma integrity_check').fetchone()==('ok',)
        assert db.execute('select max(rev) from events').fetchone()[0]==result['ui']['rev']
    return result
if __name__=='__main__':
    for name in sys.argv[1:] or APPS:
        try:
            r=gui(name,folder(name))
            (OUT/('smoke-'+name+'.json')).write_text(json.dumps(r))
        except Exception as e: print(name,repr(e),flush=True)
