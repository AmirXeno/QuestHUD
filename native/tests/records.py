from engine import *
import hashlib
def archive(kind):
 return req('archive',kind=kind)
def write(v):
 fixture.write_text(json.dumps(v,ensure_ascii=False),encoding='utf8')
def imports():
 start()
 d=req('tasks')['today']
 data={g:[] for g in 'categories periods goals projects milestones recurring quests completed daysOff sessions allocations'.split()}
 data.update(version=4,settings=dict(dayBoundary=4),reviews={d:dict(status='submitted',outcomes={'2':'notDone'})},
 categories=[dict(id=8,name='group')],quests=[dict(id=2,uid='test',title='کار روزانه',cat=8,due=1777777777777)],
 sessions=[dict(id=1,uid='time',taskId=2,status='finished',segments=[dict(start=50,end=130)])],
 allocations=[dict(id=7,uid='alloc',taskId=2,day=d,minutes=30)])
 write({**data,'quests':[]})
 assert 'error' in raw(cmd='archive',kind='import') and snap()['rev']==0
 write(data)
 archive('import')
 a=snap()
 assert a['rows']['t:test']['category'].endswith('category-8') and a['rows']['s:time']['elapsed']==80
 assert a['rows']['review:'+d]['outcomes']['test']=='notDone'
 archive('import')
 assert snap()==a
 with sqlite3.connect(home/'questhud.sqlite') as c:
  assert c.execute('SELECT hash,source FROM legacy').fetchone()==(hashlib.sha256(fixture.read_bytes()).hexdigest(),fixture.read_bytes())
 data['quests'][0]['title']='edited'
 write(data)
 archive('merge')
 conflicts=[(k,v) for k,v in snap()['rows'].items() if k.startswith('conflict:')]
 assert len(conflicts)==1,conflicts
 act('resolve',id=conflicts[0][0][9:],local=True)
 assert snap()['rows']['t:test']['title']=='edited'
 a=snap()
 exported=json.loads(Path(archive('export')).read_text(encoding='utf8'))
 assert exported['snapshot']==a and exported['history'][-1]['rev']==a['rev']
 backup=Path(archive('backup'))
 assert 'error' in raw(cmd='archive',kind='restore')
 assert req('cloud',action='status')=='Disabled'
 assert len(req('cloud',action='generate'))==43
 req('pulse')
 stop()
 print('PASS v4 import, reference/identity, reject partial input, dedup, source bytes, merge, conflict, history, backup, key generation')
 target=home.parent/('restore-'+uuid.uuid4().hex)
 target.mkdir()
 (target/'.questhud-lab').touch()
 env['QUESTHUD_BLOOD_TEST']=str(target)
 start()
 assert 'error' in raw(cmd='archive',kind='restore') and snap()['rev']==0
 shutil.copyfile(backup,fixture)
 archive('restore')
 restored=snap()
 assert restored['rev']>a['rev'] and all(restored['rows'][k]==v for k,v in a['rows'].items())
 stop()
 print('PASS clean restore, invalid source rejection and revision monotonicity')
if __name__=='__main__': imports()
