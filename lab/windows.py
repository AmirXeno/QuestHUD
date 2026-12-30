from bench import *
out=[]
for turn in range(3):
    apps=list(APPS)
    for name in apps[turn:]+apps[:turn]:
        p=folder('ui-'+name)
        for warm in [False,True]:
            try:
                result=gui(name,p,warm,5)
                result['round']=turn+1
                out.append(result)
                (OUT/'ui.json').write_text(json.dumps(out))
            except Exception as e:
                print('FAILED',p.name,warm,repr(e),flush=True)
                break
assert len(out)==18
