"""Profile the full preview separately from the two-window comparison."""
import statistics,time,math
from engine import *
def sample(n,fn):
 values=[]
 for i in range(n):
    begin=time.perf_counter_ns()
    fn(i)
    values.append(round((time.perf_counter_ns()-begin)/1e6,3))
 s=sorted(values)
 return {'n':n,**{'p'+str(k):s[math.ceil(n*k/100)-1] for k in [50,95,99]},'raw_ms':values}
def run():
 results={}
 for count in [100,1000,10000]:
    folder=home.parent/('metrics-'+uuid.uuid4().hex)
    folder.mkdir()
    (folder/'.questhud-lab').touch()
    env['QUESTHUD_BLOOD_TEST']=str(folder)
    start()
    d=req('tasks')['today']
    put('prefs:general',availability=[6]*7,notifications=False)
    stop()
    with sqlite3.connect(folder/'questhud.sqlite') as c:
        c.executemany('INSERT INTO records VALUES(?,?)',(('t:'+str(i),json.dumps(dict(title='تسک '+str(i),board='main',column='Ready',priority='Normal',estimate=25,checklist=[]),ensure_ascii=False)) for i in range(count)))
        c.execute('INSERT INTO records VALUES(?,?)',('review:'+d,json.dumps(dict(status='submitted',day=d,outcomes={str(i):'notDone' for i in range(50)}))))
    start()
    rev=snap()['rev']
    def write(i):
        out=req('dispatch',rev=rev+i,op='probe-'+str(i),action={'type':'put','key':'t:0','value':{'title':'ویرایش '+str(i),'estimate':25}})
        assert out['rev']==rev+i+1
    metrics={
      'write':sample(200,write),
      'detail':sample(100,lambda i:req('detail',id=str(i))),
      'load':sample(10,lambda i:snap()),
      'view':sample(10,lambda i:req('view')),
      'schedule_10':sample(10,lambda i:req('suggest',strategy='balanced',ids=list(map(str,range(10)))))
    }
    results[str(count)]=metrics
    print(count,{k:(v['p50'],v['p95'],v['p99']) for k,v in metrics.items()},flush=True)
    stop()
 (ROOT/'artifacts/preview-timings.json').write_text(json.dumps(results,indent=2),encoding='utf8')
if __name__=='__main__':run()
