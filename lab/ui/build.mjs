import {build} from "vite";
import {svelte} from "@sveltejs/vite-plugin-svelte";
import {mkdirSync,writeFileSync} from "node:fs";
const [{output}]=await build({configFile:false,plugins:[svelte()],build:{write:false,lib:{entry:"lab/ui/main.js",name:"QHLab",formats:["iife"]}}});
mkdirSync("artifacts/ui",{recursive:true});
writeFileSync("artifacts/ui/index.html",'<html><head><meta charset="utf-8"><style>'+output.find(v=>v.type==="asset").source+'</style></head><body style="margin:0"><script>'+output.find(v=>v.type==="chunk").code.replaceAll("</script","<\\/script")+'</script></body></html>');
