from bench import *
import datetime as dt
from contextlib import contextmanager,closing
def task(i,title=None):
    return {'title':title or f'کار {i} • test', 'board':'main','column':'Ready','priority':'Normal',
            'created':1750000000000+i,'checklist':[],'estimate':30,'inbox':True}
def put(i,title=None):
    return {'type':'put','key':f't:{i}','value':task(i,title)}
def dispatch(rev,action,op=None):
    return {'cmd':'dispatch','rev':rev,'op':op or str(uuid.uuid4()),'action':action}
def wire(q):return json.dumps(q,ensure_ascii=False,separators=(',',':')).encode()+b'\n'
def call(proc,q,allow=False,timed=False):
    data=wire(q)
    t=time.perf_counter_ns()
    proc.stdin.write(data);proc.stdin.flush()
    reply=proc.stdout.readline()
    ms=(time.perf_counter_ns()-t)/1e6
    assert reply,(q,proc.poll())
    v=json.loads(reply)
    if not allow:assert 'error' not in v,(q,v)
    if timed:return v,ms
    return v
@contextmanager
def pipe(name,p):
    proc=launch(name,p)
    try:yield proc
    finally:
        if proc.poll()==None:
            proc.stdin.close()
            assert proc.wait(10)==0
@contextmanager
def conn(p):
    assert (p/'.questhud-lab').is_file() and p.resolve().parent==(OUT/'runs').resolve()
    with closing(sqlite3.connect(p/'questhud.sqlite')) as db:
        with db:yield db
def seed(p,count,years):
    with pipe('rust',p) as x:assert call(x,{'cmd':'load'})['rev']==0
    def rows():
        for i in range(count):
            yield 't:'+str(i),json.dumps(task(i),ensure_ascii=False)
        for j in range(365*years):
            day=str(dt.date(2026,1,1)-dt.timedelta(days=j))
            yield 'review:'+day,json.dumps({'day':day,'status':'submitted','outcomes':{str(j%count):'notDone'},'note':'یادداشت'})
            yield 's:seed-'+str(j),json.dumps({'id':'seed-'+str(j),'task':str(j%count),'day':day,'elapsed':60000,'ranges':[],'status':'finished'})
    with conn(p) as db:
        db.executemany('insert into records values(?,?)',rows())
        db.executemany('insert into events values(?,?,?,?)',((j+1,f'seed-{j}',1750000000000+j*86400000,json.dumps({k:json.loads(body)})) for j,(k,body) in enumerate(db.execute("select k,body from records where k glob 'review:*' order by k"))))
def compare():
    tests=[]
    def passed(x):tests.append(x);print('PASS',x,flush=True)
    for a,b in [('rust','native'),('native','rust'),('tauri','rust')]:
        p=folder('interop')
        with pipe(a,p) as x:
            op=dispatch(0,put(1))
            old=call(x,op)
            assert old['rev']==1 and call(x,op)['rev']==1
            assert 'error' in call(x,dispatch(0,put(2)),True)
            assert 'error' in call(x,dispatch(1,put(2,'   ')),True)
            assert call(x,{'cmd':'load'})==old
            detail=call(x,{'cmd':'detail','id':'1'})
            tasks=call(x,{'cmd':'tasks'})
            assert detail['today'] and tasks['items'][0]['title']==task(1)['title']
            for other in APPS:
                # Exercise the actual read-only stdin command against an active owner.
                cli=sp.run([OUT/APPS[other],'--questhud-json'],cwd=p,input=wire({'cmd':'tasks'}),
                           capture_output=True,timeout=10,creationflags=sp.CREATE_NO_WINDOW)
                assert cli.returncode==0 and json.loads(cli.stdout)==tasks,(other,cli.stderr,cli.stdout)
                rival=launch(other,p)
                rival.stdin.close()
                assert rival.wait(5)!=0
        passed(a+' duplicate, stale revision, invalid title, writer exclusion')
        with pipe(b,p) as x:
            assert call(x,{'cmd':'load'})==old
            assert detail==call(x,{'cmd':'detail','id':'1'})
            assert tasks==call(x,{'cmd':'tasks'})
            call(x,dispatch(1,put(1,'Edited ویرایش')))
            call(x,dispatch(2,{'type':'timer','id':'1','mode':'stopwatch','minutes':25,'parallel':True}))
            time.sleep(.04)
            call(x,dispatch(3,{'type':'control','id':'1','op':'pause'}))
            call(x,dispatch(4,{'type':'finish','id':'1'}))
        with pipe(a,p) as x:
            v=call(x,{'cmd':'load'})
            assert v['rev']==5 and v['rows']['t:1']['doneDay']==detail['today']
            assert v['rows']['t:1']['title']=='Edited ویرایش'
            assert any(k.startswith('s:') and t['elapsed']>0 and t['ranges'] for k,t in v['rows'].items())
            call(x,dispatch(5,{'type':'finish','id':'1'}))
            call(x,dispatch(6,{'type':'deleteTask','id':'1'}))
        with pipe(b,p) as x:
            assert call(x,{'cmd':'tasks'})['items']==[]
        with conn(p) as db:
            assert db.execute('pragma integrity_check').fetchone()==('ok',)
            assert db.execute('select count(*) from events').fetchone()==(7,)
            assert db.execute('pragma user_version').fetchone()==(1,)
        passed(a+' → '+b+' → '+a+' SQLite, UTF-8, edit, CLI, timer, completion, trash')
    for name in APPS:
        p=folder('fault')
        with pipe(name,p) as x:call(x,dispatch(0,put(1)))
        with conn(p) as db:
            db.execute("CREATE TRIGGER reject_event BEFORE INSERT ON events BEGIN SELECT RAISE(ABORT,'lab failure'); END")
        with pipe(name,p) as x:
            assert 'error' in call(x,dispatch(1,put(2)),True)
            v=call(x,{'cmd':'load'})
            assert v['rev']==1 and 't:2' not in v['rows']
        with conn(p) as db:db.execute('drop trigger reject_event')
        passed(name+' rollback on injected event failure')
        x=launch(name,p)
        call(x,dispatch(1,{'type':'timer','id':'1','mode':'stopwatch','minutes':25,'parallel':True}))
        # Send multiple frames without waiting for acknowledgement, then terminate only this lab tree.
        data=b''.join(wire(dispatch(i,put(i))) for i in range(2,16))
        x.stdin.write(data);x.stdin.flush()
        time.sleep(.002)
        for child in psutil.Process(x.pid).children():
            if child.name()=='core.exe':child.kill();child.wait(4)
        if x.poll() is None:x.kill()
        x.wait(5)
        with conn(p) as db:
            assert db.execute('pragma integrity_check').fetchone()==('ok',)
            n=db.execute('select max(rev) from events').fetchone()[0]
            assert db.execute("select count(*) from records where k glob 't:*'").fetchone()[0]==n-1
        with pipe(name,p) as x:
            v=call(x,{'cmd':'load'})
            assert v['rev']==n+1 and v['rows']['timer:1']['status']=='recovery'
        passed(name+' forced exit under queued writes, restart and uncertain timer')
        with conn(p) as db:db.execute('pragma user_version=2')
        bad=launch(name,p);bad.stdin.close()
        assert bad.wait(6)!=0
        passed(name+' rejected newer schema')
    (OUT/'checks.json').write_text(json.dumps(tests,ensure_ascii=False),encoding='utf-8')
def scale():
    data=[]
    for count in (100,1000,10000,50000):
        for years in (1,5):
            for name in APPS:
                p=folder('scale-'+name);seed(p,count,years)
                r=dict(name=name,count=count,years=years,load=[],read=[],write=[])
                with pipe(name,p) as x:
                    for j in range(4):
                        v,d=call(x,{'cmd':'load'},timed=True)
                        assert len(v['rows'])==count+730*years
                        if j:r['load'].append(d)
                    rev=v['rev']
                    for j in range(100):
                        v,d=call(x,{'cmd':'detail','id':str(j)},timed=True)
                        assert v['item']['title']==task(j)['title']
                        r['read'].append(d)
                    start=time.perf_counter()
                    for j in range(1000):
                        v,d=call(x,dispatch(rev,put(j%count,'اصلاح '+str(j))),timed=True)
                        assert v['rev']==rev+1
                        rev+=1;r['write'].append(d)
                    r['throughput']=1000/(time.perf_counter()-start)
                    r['privateMiB']=sample(x)['privateMiB']
                t=time.perf_counter()
                with pipe(name,p) as x:
                    assert call(x,{'cmd':'detail','id':str(999%count)})['rev']==rev
                    r['reopen']=(time.perf_counter()-t)*1000
                with conn(p) as db:
                    assert db.execute('pragma integrity_check').fetchone()==('ok',)
                    assert db.execute('select count(*) from events').fetchone()==(rev,)
                data.append(r)
                (OUT/'scale.json').write_text(json.dumps(data))
                print(name,count,years,round(statistics.median(r['write']),3),round(r['throughput']),flush=True)
if __name__=='__main__':
    if 'scale' in sys.argv:scale()
    else:compare()
