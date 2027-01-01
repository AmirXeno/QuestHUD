// Check the local report's selectors and chart logic without a browser or network.
import fs from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const html=fs.readFileSync('lab/report/index.html','utf8');
const program=html.split('<script>').pop().split('</script>')[0];
const nodes=new Map([...html.matchAll(/ id="([^"]+)"/g)].map(([,id])=>[id,{value:'',innerHTML:''}]));
const get=id=>{assert(nodes.has(id),id);return nodes.get(id)};
const buttons=['desktop','scale','health','arch'].map(tab=>({dataset:{tab},setAttribute(){}}));
const scores={};
for(const name of ['rust','tauri','native']){
  nodes.set('total'+name,{});
  scores['input.'+name]=Array.from({length:5},()=>({value:'8',validity:{valid:true}}));
}
get('q').value='p95'; get('count').value='50000';get('years').value='5';get('quant').value='p95';
get('soak').appendChild=()=>{};
const ctx={window:{},document:{createElement:()=>({}),getElementById:get,querySelectorAll:s=>s==='nav button'?buttons:scores[s]}};
if(fs.existsSync('lab/report/soak.js')){
  const text=fs.readFileSync('lab/report/soak.js','utf8');
  ctx.window.soak=JSON.parse(text.slice('window.soak='.length).trim().replace(/;$/,''));
  nodes.set('sgraph',{});
}
vm.runInNewContext(program,ctx,{timeout:3000});
for(const button of buttons){
  button.onclick();
  assert.equal(get(button.dataset.tab).hidden,false);
}
for(const q of ['p50','p95','p99'])for(const years of [1,5])for(const count of [100,1000,10000,50000]){
  get('q').value=get('quant').value=q;
  get('years').value=years;get('count').value=count;
  get('count').onchange();
  for(const key of ['ui','db','curve','ram','build']){
    assert(get(key).innerHTML.length>100);
    assert(!/NaN|undefined|Infinity/.test(get(key).innerHTML),key);
  }
}
for(let n=0;n<6;n++){get('run').value=n;get('run').onchange();assert(get('ram').innerHTML.includes('polyline'));}
get('weights').oninput();assert.equal(get('totalnative').textContent,'80');
console.log('PASS report logic: tabs, 24 filter combinations, 6 traces, weights.');
