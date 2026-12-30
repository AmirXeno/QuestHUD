import engine
from engine import *
import time,statistics
def baseline(q):
    proc=sp.Popen([ROOT/'artifacts/reference.exe','--pipe'],cwd=home,stdin=sp.PIPE,stdout=sp.PIPE,creationflags=sp.CREATE_NO_WINDOW)
    out,_=proc.communicate((json.dumps(q,ensure_ascii=False)+'\n').encode(),timeout=15)
    assert proc.returncode==0 and out
    return json.loads(out)
def test():
    reference=(ROOT/'artifacts/reference.exe').exists()
    if reference:
        result=baseline(dict(cmd='dispatch',op='from-rust',rev=0,action=dict(type='put',key='t:rust',value={'title':'آزمایش مرجع'})))
        assert result['rev']==1,result
    start()
    if reference: assert snap()['rows']['t:rust']['title']=='آزمایش مرجع'
    d=req('tasks')['today']
    day=lambda i:(dt.date.fromisoformat(d)+dt.timedelta(days=i)).isoformat()
    for k in ('project','period','goal','category','milestone','workspace'):
        put(k+':ref',title=k,notes='فارسی')
    put('board:custom',title='Board',columns=['Ready','Doing','Done'])
    for i in 'ab':
        put('t:'+i,title='Task '+i,project='ref',board='custom',column='Ready',due=day(-2),checklist=[dict(title='note',done=False)])
    act('reorder',id='b',before='a')
    put('layout:order:'+d,ids=['b','a'])
    for i in ['period','goal','project']:
        act('planTrash',key=i+':ref',restore=False)
        act('planTrash',key=i+':ref',restore=True)
    put('prefs:general',trackingStart=day(-3),availability=[2]*7,notifications=False)
    pending=req('pending_reviews')
    assert day(-3) in pending and pending==sorted(pending,reverse=True)
    act('review',value=dict(status='skipped',day=day(-3)))
    assert day(-3) not in req('pending_reviews')
    put('review:'+d,status='draft',day=d,outcomes={'a':'skipped'})
    assert next(i for i in req('unfinished')['items'] if i['id']=='a')['reason']==''
    act('allocate',id='a',minutes=40,day=d)
    act('allocate',id='b',minutes=40,day=d)
    act('allocate',id='b',minutes=40,day=day(2))
    act('review',value=dict(status='submitted',day=d,outcomes={'a':'notDone','b':'notDone'}))
    act('timer',mode='countdown',minutes=1,id='a')
    assert not req('suggest',ids=['a','b'],strategy='asap')['proposal']['moves']
    engine.p.kill()
    engine.p.wait(10)
    start()
    assert snap()['rows']['timer:a']['status']=='recovery'
    act('timer',mode='countdown',minutes=1,id='a')
    def expire():
        with sqlite3.connect(home/'questhud.sqlite') as c:
            at=int(time.time()*1000)-50
            c.execute("""UPDATE records SET body=json_set(body,'$.until',?,'$.since',?) WHERE k='timer:a'""",(at,at-60000))
        req('pulse')
        return snap()['rows']['timer:a']
    t=expire()
    assert t['status']=='expired' and t['elapsed']==60000,t
    act('control',op='extend',id='a')
    act('control',op='finish',id='a')
    act('timer',mode='pomodoro',minutes=1,id='a')
    assert expire()['status']=='break'
    assert expire()['status']=='ready'
    act('control',op='focus',id='a')
    act('control',op='finish',id='a')
    sid=next(k for k in snap()['rows'] if k.startswith('s:'))
    for op in ('edit','note','remove','restore'):
        act('correct',op=op,key=sid,day=d,minutes=6,note='edited')
    assert snap()['rows'][sid]['elapsed']==360000
    print('PASS plans, checklist, ordering, tracking boundary, draft preserves overdue, future booking, timer guard, forced exit recovery, countdown, Pomodoro, correction')
    for policy in ('independent','consolidate','after','habit'):
        put('routine:'+policy,title=policy,policy=policy,start=day(-2),every=1,repeat='daily',state='active',minutes=20)
    rows=snap()['rows']
    for policy,n in [('independent',3),('consolidate',1),('after',1),('habit',1)]:
        assert sum(k.startswith('occ:'+policy+':') for k in rows)==n,policy
    assert len([k for k in rows if k.startswith('miss:')])==2
    put('off:break',start=d,end=day(2))
    assert snap()['rows']['t:occ-habit-'+d]['suppressed']
    act('clearOff',start=d,end=d)
    assert not snap()['rows']['t:occ-habit-'+d]['suppressed']
    assert req('capacity',days=2)['days'][1]['off']
    assert not req('suggest',ids=['a'],horizon=3,strategy='deadline')['proposal']['moves']
    assert req('suggest',ids=['a'],horizon=5,strategy='deadline')['proposal']['moves'][0]['day']==day(3)
    before=snap()
    stop()
    if reference:
        rust=baseline(dict(cmd='load'))
        assert rust==before,(set(rust['rows'])^set(before['rows']))
        print('PASS Rust reference → Blood preview → Rust reference, complete snapshot equality')
    print('PASS 4 routine policies, suppression, time off split, deadline strategy')
    with sqlite3.connect(home/'questhud.sqlite') as c:c.execute('PRAGMA user_version=2')
    assert sp.run([EXE,'--pipe'],input=b'',capture_output=True,env=env,timeout=10).returncode==7
    print('PASS unknown DB version fails closed')
if __name__=='__main__': test()
