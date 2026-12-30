<script>
 import {onMount,tick} from 'svelte';
 const query=new URLSearchParams(location.search);
 const widget=query.get("window")==="widget", bench=query.get("bench")==="1";
 const api=window.__TAURI__, native=window.chrome.webview;
 let rows=$state.raw({}), rev=$state(-1), now=$state(Date.now()), title=$state(""), error=$state("");
 let pending, waitAck, queue=Promise.resolve(), ready=false, lastAck=-1;
 const visible=$derived(Object.keys(rows).filter(k=>k.startsWith('t:')&&!rows[k].removed));
 function post(line){
   if(api) return api.core.invoke("packet",{line}).catch(fail);
   native.postMessage(line);
 }
 function fail(e){error=String(e); if(bench)post("!metrics"+JSON.stringify({error}));}
 function patch(u){
   if(u.rev<=rev)return;
   if(rev>=0 && u.rev!==rev+1) throw Error("Unexpected revision");
   if(rev<0)rows=u.rows;
   else {Object.assign(rows,u.rows);rows={...rows};}
   rev=u.rev;
 }
 async function receive(s){
   if(s.startsWith("!ack")){
     lastAck=Number(s.slice(4)); waitAck?.(); return;
   }
   const u=JSON.parse(s.slice(1));
   if(s[0]==="R"){pending(u);return;}
   if(u.error)return;
   patch(u);await tick();
   if(widget)post("!ack"+rev);
 }
 async function ask(req){
   const u=await new Promise(resolve=>{pending=resolve;post(JSON.stringify(req));});
   if(u.error)throw Error(u.error);
   patch(u);await tick();
 }
 function send(action){
   const job=queue.then(()=>ask({cmd:"dispatch",rev,op:crypto.randomUUID(),action}));
   queue=job.catch(fail);return job;
 }
 function save(k,value){return send({type:"put",key:k,value})}
 function add(){
   if(!title.trim())return;
   save("t:"+crypto.randomUUID(),{title:title.trim(),created:Date.now(),board:"main",column:"Ready",inbox:true,priority:"Normal",checklist:[]});
   title="";
 }
 const delay=ms=>new Promise(r=>setTimeout(r,ms));
 async function synced(){
   if(lastAck>=rev)return;
   await new Promise((ok,bad)=>{
     const timeout=setTimeout(()=>bad(Error("widget timeout")),5000);
     waitAck=()=>{if(lastAck>=rev){clearTimeout(timeout);waitAck=null;ok();}};
   });
 }
 async function measure(){
   const samples=[],sync=[],create=[];
   const start=performance.now();
   while(lastAck<0 && performance.now()-start<10000)await delay(20);
   await delay(350);
   for(let i=0;i<32;i++){
     const a=performance.now();
     await save("t:trial-"+i,{title:"Task "+i+" • آزمایش",created:Date.now(),board:"main",column:"Ready",priority:"Normal",checklist:[],inbox:true});
     create.push(performance.now()-a);await synced();
   }
   for(let i=0;i<100;i++){
     const a=performance.now();
     await send({type:"finish",id:"trial-0"});samples.push(performance.now()-a);
     await synced();sync.push(performance.now()-a);
   }
   for(const id of ["trial-0","trial-1"])await send({type:"timer",id,mode:"stopwatch",minutes:25,parallel:true});
   await synced();await delay(200);
   for(const id of ["trial-0","trial-1"])await send({type:"control",id,op:"pause"});
   await synced();
   await post("!pass");await post("!unlock");
   post("!metrics"+JSON.stringify({samples,sync,create,rev,widget:lastAck}));
 }
 onMount(()=>{
   const timer=setInterval(()=>now=Date.now(),1000);
   (async()=>{
      if(api)await api.event.listen("frame",e=>receive(e.payload).catch(fail));
      else native.addEventListener("message",e=>receive(e.data).catch(fail));
      await ask({cmd:"load"}); ready=true; post("!ready");
      if(widget)post("!ack"+rev);
      if(!widget && bench)await measure();
   })().catch(fail);
   return ()=>clearInterval(timer);
 });
</script>
<main class:widget>
  <header><b>QuestHUD</b><span>LAB / {widget?"WIDGET":"WORKSPACE"}</span>
    {#if widget}<button onpointerdown={()=>post("!drag")}>⠿</button><button onclick={()=>post("!hide")}>−</button>
    {:else}<button onclick={()=>post("!unlock")}>Show widget</button><button onclick={()=>post("!pass")}>Pass clicks</button>{/if}
  </header>
  <h1>{widget?"Focus":"Tasks"} <small>{visible.length}</small></h1>
  <form onsubmit={e=>{e.preventDefault();add()}}><input dir="auto" placeholder="Add a task…" bind:value={title}/><button>Add</button></form>
  {#if error}<p role="alert">{error}</p>{/if}
  {#each visible.slice(-80).reverse() as key (key)}
    {@const id=key.slice(2)}
    {@const t=rows[key]}
    {@const timer=rows["timer:"+id]}
    {@const running=timer?.status==="running"}
    <article>
      <button aria-label="Toggle completion" onclick={()=>send({type:"finish",id})}>{t.done?"✓":"○"}</button>
      <input class:done={t.done} aria-label="Edit title" dir="auto" value={t.title} onchange={e=>save(key,{...t,title:e.currentTarget.value})}/>
      {#if !t.done}
      <button onclick={()=>send(running?{type:"control",id,op:"pause"}:{type:"timer",id,mode:"stopwatch",minutes:25,parallel:true})}>{running?"Ⅱ":"▷"} {timer?.id?Math.floor((timer.elapsed+(running?Math.max(now-timer.since,0):0))/1000)+"s":""}</button>
      {/if}
      <button aria-label="Move to trash" onclick={()=>send({type:"deleteTask",id})}>×</button>
    </article>
  {/each}
  <footer>REV {rev}  ·  ISOLATED PROFILE  ·  {visible.length>80?"LAST 80":"LOCAL"}</footer>
</main>
<style>
 :global(body){background:#11151c;color:#ecf0f3;font:14px "Segoe UI",sans-serif}
 main{max-width:920px;margin:auto;padding:28px}.widget{padding:14px}
 header,article,form{display:flex;align-items:center;gap:6px}header b{font-size:18px}
 header span,footer,small{font:11px Consolas;color:#88d5bd;letter-spacing:1px;margin-right:auto}
 h1{font-size:26px;margin:26px 0 16px}article{padding:9px 0;border-bottom:1px solid #29313a}
 button,input{color:inherit;background:#232c36;border:0;border-radius:6px;padding:8px;font:inherit;min-width:0}
 button{cursor:pointer}button:hover,form button{background:#a2e8cc;color:#121923}
 input{flex:1}article input{background:none}.done{text-decoration:line-through;color:#9daab2}
 form{margin-bottom:12px}footer{margin-top:24px}p{color:#ffa69a}
</style>
