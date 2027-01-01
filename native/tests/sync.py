import engine as client
from engine import *
env['QH_FAKE_VAULT']='1'
def select(folder):
 env['QUESTHUD_BLOOD_TEST']=str(folder)
 start()
def connect(key):
 return raw(cmd='cloud',action='connect',config={'key':key,'email':'test@example.invalid','password':'fake','public':'sb_publishable_fake','project':'a'*20})
def sync():
 return raw(cmd='cloud',action='sync')
select(home)
key=req('cloud',action='generate')
wrong=req('cloud',action='generate')
put('t:id',title='private task',priority='Normal')
assert connect(key)=='Up to date'
first=(home/'mock.json').read_text()
assert 'private task' not in first and key not in first
one=client.p
other=home.parent/('second-'+uuid.uuid4().hex)
other.mkdir()
(other/'.questhud-lab').touch()
select(other)
two=client.p
shutil.copy(home/'mock.json',other)
assert 'error' in connect(wrong) and snap()['rev']==0
assert connect(key)=='Up to date' and snap()['rows']['t:id']['title']=='private task'
put('t:id',title='other',priority='Normal')
assert sync()=='Up to date'
client.p=one
put('t:id',title='private task',priority='High')
shutil.copy(other/'mock.json',home)
assert sync()=='Up to date'
assert snap()['rows']['t:id']['title']=='other' and snap()['rows']['t:id']['priority']=='High'
put('t:id',title='first change',priority='High')
assert sync()=='Up to date'
client.p=two
put('t:id',title='second change',priority='Normal')
shutil.copy(home/'mock.json',other)
assert sync()=='Up to date'
assert any(k.startswith('conflict:') for k in snap()['rows'])
assert req('cloud',action='disconnect')=='Disconnected'
stop()
client.p=one
put('t:id',title='local pending')
prev=snap()
for f in ['concurrent','offline']:
 (home/f).touch()
 assert 'error' in sync() and snap()==prev
 (home/f).unlink()
(home/'mock.json').write_text(first)
assert 'rollback' in sync()['error'] and snap()==prev
stop()
print('PASS simulated Supabase, encrypted round trip, wrong key, independent edits, conflict, stale CAS, network loss and rollback')
