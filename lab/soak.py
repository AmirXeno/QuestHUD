"""A bounded eight-hour real-time engine soak; no WebViews or network."""
from engine import *
from contextlib import ExitStack
from datetime import datetime
import traceback
DURATION=8*3600
dest=ROOT/'lab'/'report'
dest.mkdir(exist_ok=True)
def write(path,text):
    tmp=path.with_suffix('.partial')
    tmp.write_text(text,encoding='utf-8')
    tmp.replace(path)
def save(state):
    data=json.dumps(state,separators=(',',':'))
    write(OUT/'soak.json',data)
    write(dest/'soak.js','window.soak='+data+';\n')
def run():
    state={'status':'running','start':datetime.now().astimezone().isoformat(),'pid':os.getpid(),'seconds':0,'samples':[]}
    try:
        with ExitStack() as stack:
            engines={}
            for name in APPS:
                p=folder('endurance-'+name)
                seed(p,100,1)
                x=stack.enter_context(pipe(name,p))
                engines[name]=x
                assert call(x,{'cmd':'load'})['rev']==365
            start=time.monotonic()
            i=0
            while True:
                dtm=time.monotonic()-start
                row={'s':round(dtm,1)}
                for name,x in engines.items():
                    v,ms=call(x,dispatch(365+i,put(i%100,'سلام '+str(i))),timed=True)
                    assert v['rev']==366+i
                    v=call(x,{'cmd':'detail','id':str(i%100)})
                    assert v['item']['title']=='سلام '+str(i)
                    if i%10==0:assert call(x,{'cmd':'load'})['rev']==366+i
                    stats=sample(x)
                    row[name]={'privateMiB':round(stats['privateMiB'],3),'ms':round(ms,3),'cpu':round(stats['seconds'],3)}
                state['samples'].append(row)
                state['seconds']=int(dtm)
                save(state)
                if dtm>=DURATION:break
                if (OUT/'stop-soak').exists():
                    state['status']='stopped';save(state);return
                i+=1
                time.sleep(min(60,DURATION-dtm))
        state['status']='complete'
    except BaseException as e:
        state['status']='failed';state['error']=type(e).__name__
        traceback.print_exc()
    save(state)
if __name__=='__main__':run()
