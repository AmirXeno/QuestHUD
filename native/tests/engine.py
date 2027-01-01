from pathlib import Path
import datetime as dt,os,subprocess as sp,json,uuid,sqlite3,shutil,sys
ROOT=Path(__file__).resolve().parents[2]
STAGE=ROOT/('artifacts/candidate' if os.getenv('QH_CANDIDATE')=='1' else 'artifacts')
EXE=STAGE/'next/QuestHUD-Blood.exe'
home=ROOT/'artifacts/runs'/('preview-'+uuid.uuid4().hex)
home.mkdir(parents=True)
(home/'.questhud-lab').touch()
fixture=home/'source'
env={**os.environ,'QUESTHUD_BLOOD_TEST':str(home),'QH_FIXTURE':str(fixture)}
def start():
    global p
    p=sp.Popen([EXE,'--pipe'],stdin=sp.PIPE,stdout=sp.PIPE,text=True,encoding='utf8',env=env)
def stop():
    p.stdin.close()
    assert p.wait(10)==0
def exchange(process,q):
    process.stdin.write(json.dumps(q,ensure_ascii=False)+'\n')
    process.stdin.flush()
    s=process.stdout.readline()
    assert s,(process.poll(),q)
    return json.loads(s)
def raw(**q):
    return exchange(p,q)
def req(cmd,**q):
    out=raw(cmd=cmd,**q)
    assert not isinstance(out,dict) or 'error' not in out,(cmd,q,out)
    return out
def snap():
    return req('load')
def act(type,**kw):
    return req('dispatch',op=uuid.uuid4().hex,rev=snap()['rev'],action=dict(type=type,**kw))['rows']
def put(key,**kw):
    return act('put',key=key,value=kw)
def cli(executable=None,**q):
    r=sp.run([executable or EXE,'--questhud-json'],input=json.dumps(q)+'\n',text=True,encoding='utf8',capture_output=True,env=env,timeout=90)
    assert r.returncode==0,(r.returncode,r.stderr)
    return json.loads(r.stdout)
def test():
    start()
    assert snap()==dict(rev=0,rows={})
    d=req('tasks')['today']
    day=lambda i:(dt.date.fromisoformat(d)+dt.timedelta(days=i)).isoformat()
    put('prefs:general',availability=[1]*7)
    for i in 'abc':
        put('t:'+i,title='آزمایش '+i,estimate=90,column='Ready',board='main')
        act('plan',id=i,day=d,minutes=30)
    put('review:'+d,day=d,status='draft',outcomes={'a':'notDone'})
    assert req('view')['items']==[]
    end=dict(day=d,status='submitted',outcomes=dict(a='notDone',b='skipped',c='done'))
    act('review',value=end)
    items={i['id']:i for i in req('view')['items']}
    assert items['a']['reason']=='' and items['a']['afterToday'] and items['b']['reason'] and 'c' not in items,items
    opts=dict(ids=['a','b'],strategy='balanced',minimum=30,horizon=5,split=True)
    proposal=req('suggest',**opts)['proposal']
    moves=proposal['moves']
    assert len(moves)==2 and sum(i['minutes'] for i in moves)==90 and all(i['id']=='a' and i['day']>d for i in moves),proposal
    prev=snap()
    assert 'error' in raw(cmd='dispatch',op='stale',rev=0,action={'type':'baseline'})
    assert 'error' in raw(cmd='dispatch',op='invalid',rev=prev['rev'],action=dict(type='transfer',today=d,moves=moves+[moves[-1]]))
    assert snap()==prev
    rows=act('transfer',moves=moves,today=d)
    assert rows['a:'+d+':a']['reviewedMove']
    assert not req('suggest',**opts)['proposal']['moves']
    put('review:'+d,**{**end,'status':'draft'})
    act('review',value=end)
    assert snap()['rows']['review:'+d]['outcomes']==end['outcomes']
    print('PASS draft, Missed, Skipped, split, stale, atomic rollback, duplicate protection, review reopen')
    act('timer',mode='stopwatch',minutes=25,id='a')
    act('timer',mode='pomodoro',minutes=25,id='b')
    assert snap()['rows']['timer:a']['status']=='paused'
    act('control',op='finish',id='a')
    act('log',day=d,id='a',minutes=20)
    act('deleteTask',id='b')
    act('restoreTask',id='b')
    put('routine:r',title='Daily',start=d,state='active',repeat='daily',policy='habit',every=1,minutes=15)
    agenda=req('agenda',days=3)
    assert all(any(t['routine'] for t in row['tasks']) for row in agenda['days']),agenda
    put('off:x',start=day(1),end=day(1))
    assert req('capacity',days=2)['days'][1]['off']
    act('clearOff',start=day(1),end=day(1))
    assert not req('capacity',days=2)['days'][1]['off']
    print('PASS timers, manual log, trash, routines, calendar projection and time off')
    req('pending_reviews')
    batch=dict(op='skill-'+uuid.uuid4().hex,rev=snap()['rev'],action=dict(type='taskBatch',today=d,changes=[dict(kind='t',id='added',create=True,fields=dict(title='Test'))]))
    assert 'error' in cli(cmd='apply',request=batch)
    assert cli(cmd='agenda',days=3)==req('agenda',days=3)
    stop()
    assert cli(cmd='preview',request=batch)['changed']==['t:added']
    assert cli(cmd='apply',request=batch)['changed']==1
    assert cli(cmd='apply',request=batch)['alreadyApplied']
    start()
    assert 't:added' in snap()['rows']
    print('PASS offline client, writer exclusion, preview, apply, retry and restart')
    stop()
if __name__=='__main__':
    test()
