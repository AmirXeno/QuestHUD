import { build } from "vite";
import { svelte } from "@sveltejs/vite-plugin-svelte";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
const version = JSON.parse(readFileSync("package.json", "utf8")).version;
const [{ output }] = await build({
  configFile: false,
  plugins: [
    {
      name: "blood-labels",
      enforce: "pre",
      transform(code, id) {
        if (id.endsWith("/Updates.svelte"))
          return {
            map: null,
            code: code
              .replace("QuestHUD Next v", "QuestHUD Blood v")
              .replace(
                "No stable release found on GitHub.",
                "No signed Blood package in the latest release.",
              ),
          };
        if (id.endsWith("/model.svelte.ts"))
          return { map: null, code: code.replace("Launch QuestHUD Next", "Launch QuestHUD Blood") };
        if (id.endsWith("/App.svelte"))
          return {
            map: null,
            code: code
              .replace("Local · {layout}", `Blood v${version} · {layout}`)
              .replace(
                "Choose your starting layout",
                "Blood · Choose your starting layout",
              ),
          };
      },
    },
    svelte(),
  ],
  resolve: {
    alias: [
      {
        find: /^@tauri-apps\/api\/(core|event|window)$/,
        replacement: resolve("native/bridge.ts"),
      },
    ],
  },
  build: {
    write: false,
    lib: { entry: "src/main.ts", name: "QuestHUD", formats: ["iife"] },
  },
});
const js = output
  .find((v) => v.type === "chunk")
  .code.replaceAll("</script", "<\\/script");
const css = output
  .filter((v) => v.type === "asset" && v.fileName.endsWith(".css"))
  .map((v) => v.source)
  .join("\n");
const stage = process.env.QH_CANDIDATE === "1" ? "artifacts/candidate" : "artifacts";
mkdirSync(stage + "/next/ui", { recursive: true });
writeFileSync(
  stage + "/next/ui/index.html",
  "<html lang=\"en\"><head><meta charset=\"utf-8\"><meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; img-src data:; font-src data:; base-uri 'none'; form-action 'none'\"><title>QuestHUD Blood</title><style>body{margin:0;background:#171822}" +
    css +
    '</style></head><body><main id="root"></main><script>if(location.search.includes("test"))window.onerror=(m,s,l,c)=>chrome.webview.postMessage("!fail:"+m+" "+l+" "+c)</script><script>' +
    js +
    "</script></body></html>",
);
