// Exactly one outstanding RPC per WebView. Events arrive independently.
const web = (window as any).chrome.webview;
const post = (s: string) => web.postMessage(s);
const listeners = new Map<string, Set<Function>>();
const queue: { data: string; resolve: Function; reject: Function }[] = [];
function emit(event: string, payload?: unknown) {
  listeners.get(event)?.forEach((f) => f({ payload }));
}
export async function listen<T>(
  event: string,
  handler: (e: { payload: T }) => void,
) {
  if (!listeners.has(event)) listeners.set(event, new Set());
  listeners.get(event)!.add(handler);
  return () => {
    listeners.get(event)?.delete(handler);
  };
}
web.addEventListener("message", ({ data: s }: { data: string }) => {
  if (s.startsWith("!")) {
    if (s === "!widget-reset") compact = false;
    const i = s.indexOf(":");
    emit(
      i < 0 ? s.slice(1) : s.slice(1, i),
      i < 0 ? undefined : s.slice(i + 1),
    );
    return;
  }
  if (s[0] === "E") {
    emit("change", JSON.parse(s.slice(1)));
    return;
  }
  if (s[0] !== "R" || !queue.length) return;
  const item = queue.shift()!;
  try {
    const out = JSON.parse(s.slice(1));
    if (out?.error) item.reject(out.error);
    else item.resolve(out);
  } catch (e) {
    item.reject(e);
  }
  if (queue.length) post(queue[0].data);
});
export const isTauri = () => true;
export const getCurrentWindow = () => ({ hide: () => post("!hide") });
let compact = false;
export async function invoke<T>(cmd: string, args: any = {}): Promise<T> {
  if (cmd === "window_action") {
    post("!" + args.action);
    return undefined as T;
  }
  if (cmd === "widget_height") {
    compact = !!args.height;
    post("!height:" + (args.height ?? 0));
    return undefined as T;
  }
  const data =
    cmd === "startup"
      ? "!startup:" + String(args.enabled)
      : cmd === "monitors"
        ? "!monitors"
        : JSON.stringify(
            cmd === "dispatch"
              ? { cmd, ...args.request }
              : cmd === "unfinished_view"
                ? args.options
                : { cmd, ...args },
          );
  return new Promise((resolve, reject) => {
    queue.push({ data, resolve, reject });
    if (queue.length === 1) post(data);
  });
}
// Only the main WebView controls the native caption.
if (new URLSearchParams(location.search).has("main")) {
  window.addEventListener("DOMContentLoaded", () => {
    const app = document.querySelector(".app");
    if (!app) return;
    let last = "";
    const update = () => {
      const mode = app.classList.contains("light") ? "light" : "dark";
      if (mode !== last) post("!caption:" + mode);
      last = mode;
    };
    new MutationObserver(update).observe(app, { attributeFilter: ["class"] });
    update();
  });
}
// WebView2 owns the mouse over the client area, including the frameless
// edges. Hand just those edge drags back to Windows for native resizing.
if (new URLSearchParams(location.search).has("widget")) {
  const edge = (e: PointerEvent) => {
    if (compact) return 0;
    const x = e.clientX < 5 ? 1 : e.clientX >= innerWidth - 5 ? 2 : 0;
    return e.clientY < 5 ? 3 + x : e.clientY >= innerHeight - 5 ? 6 + x : x;
  };
  const cursors = ["", "ew", "ew", "ns", "nwse", "nesw", "ns", "nesw", "nwse"];
  document.addEventListener("pointermove", (e) => {
    const side = edge(e);
    document.body.style.cursor = side ? cursors[side] + "-resize" : "";
  });
  document.addEventListener(
    "pointerdown",
    (e) => {
      const side = edge(e);
      if (e.button === 0 && side) {
        e.preventDefault();
        e.stopImmediatePropagation();
        post("!size:" + side);
      }
    },
    true,
  );
}
document.addEventListener("pointerdown", (e) => {
  if (
    e.button === 0 &&
    (e.target as Element).closest("[data-tauri-drag-region]")
  )
    post("!drag");
});
if (new URLSearchParams(location.search).has("test")) {
  window.addEventListener("error", (e) => post("!fail:" + e.message));
  window.addEventListener("unhandledrejection", (e) =>
    post("!fail:" + String(e.reason)),
  );
  window.addEventListener("load", async () => {
    const snap = await invoke<any>("load");
    const data = await invoke<any>("unfinished_view", {
      options: { cmd: "view" },
    });
    const widget = location.search.includes("widget"),
      bell = location.search.includes("bell");
    if (!widget && !bell)
      document
        .querySelector<HTMLButtonElement>(".welcome .choices button")
        ?.click();
    const selector = bell
      ? "button.primary"
      : widget
        ? "[data-tauri-drag-region]"
        : '[title="Show widget"]';
    for (let i = 0; i < 100 && !document.querySelector(selector); i++)
      await new Promise((r) => setTimeout(r, 100));
    if (!document.querySelector(selector) || !snap.rows || !data.days?.length)
      post("!fail:" + document.body.innerText.slice(0, 250));
    else {
      if (!widget && !bell) {
        if (snap.rows["prefs:lab"]?.navigation) {
          // Measure a real page change through Svelte and WebView2. Wait for
          // the fixture rows, including layout, before starting another trip.
          const visit = (title: string, ready: () => boolean) =>
            new Promise<number>((resolve) => {
              const button = document.querySelector<HTMLButtonElement>(
                'aside button[title="' + title + '"]',
              )!;
              const observer = new MutationObserver(() => {
                if (button.classList.contains("active") && ready()) {
                  observer.disconnect();
                  resolve(performance.now() - start);
                }
              });
              observer.observe(document.body, { childList: true, subtree: true });
              const start = performance.now();
              button.click();
            });
          for (let i = 0; i < 26; i++) {
            const elapsed = await visit("Unfinished Tasks", () => {
              const rows = document.querySelectorAll<HTMLElement>(
                'section.queue input[aria-label^="Select Task t"]',
              );
              return rows.length === 10 && rows[9].offsetWidth > 0;
            });
            post("!navigation:" + elapsed.toFixed(2));
            await visit("Today", () => !document.querySelector("section.queue"));
          }
        }
        const current = await invoke<any>("load");
        async function put(key: string, value: unknown) {
          const r = await invoke<any>("dispatch", {
            request: {
              action: { type: "put", key, value },
              op: crypto.randomUUID(),
              rev: current.rev,
            },
          });
          emit("change", r);
          current.rev = r.rev;
          await Promise.resolve();
        }
        let count = 0;
        for (const layout of [
          "Fusion",
          "Carbon",
          "Daybook",
          "Orbit",
          "Planner",
          "Board",
          "Focus",
        ]) {
          await put("layout:main:home", { layout });
          for (const palette of [
            "Orbit",
            "Carbon",
            "Daybook",
            "Planner",
            "Board",
            "Focus",
          ]) {
            for (const mode of ["light", "dark"]) {
              await put("layout:main:home:" + layout, { palette, mode });
              const root = document.querySelector<HTMLElement>(".app")!;
              if (
                root.dataset.theme !== palette ||
                root.dataset.layout !== layout ||
                root.classList.contains("light") !== (mode === "light") ||
                !root.offsetWidth
              )
                throw Error("Appearance failed " + [layout, palette, mode]);
              count++;
            }
          }
        }
        if (count !== 84) throw Error("Incomplete appearance test");
        if (snap.rows["prefs:lab"]?.checkCounts) {
          const openPage = (page: string) =>
            document.querySelector<HTMLButtonElement>('aside button[title="' + page + '"]')!.click();
          const verifyCounts = async (n: number, lanes?: number[]) => {
            await invoke("load");
            const page = lanes ? "Board" : "All tasks";
            const badge = document.querySelector('aside button[title="' + page + '"] small');
            const heading = document.querySelector(".heading .task-count");
            if (Number(badge?.textContent) !== n ||
                heading?.textContent?.trim() !== n + (n === 1 ? " task" : " tasks") ||
                document.querySelectorAll(".main article[data-task]").length !== n)
              throw Error("Mismatched task count on " + page + ", expected " + n);
            if (lanes) {
              const columns = document.querySelectorAll(".lane");
              if (columns.length !== lanes.length) throw Error("Missing columns");
              columns.forEach((col, i) => {
                if (Number(col.querySelector(".task-count")?.textContent) !== lanes[i] ||
                    col.querySelectorAll("article[data-task]").length !== lanes[i])
                  throw Error("Mismatched lane count " + i);
              });
            }
          };
          const search = (value: string) => {
            const input = document.querySelector<HTMLInputElement>("#search")!;
            input.value = value;
            input.dispatchEvent(new Event("input", { bubbles: true }));
          };
          openPage("Board");
          await verifyCounts(2, [0, 1, 0, 0, 1]);
          search("Alpha");
          await verifyCounts(1, [0, 1, 0, 0, 0]);
          search("");
          const board = document.querySelector<HTMLSelectElement>('select[aria-label="Board"]')!;
          board.value = "work";
          board.dispatchEvent(new Event("change", { bubbles: true }));
          await verifyCounts(1, [1, 0]);
          await put("t:new", { title: "New", board: "work", column: "Queued" });
          await verifyCounts(2, [2, 0]);
          openPage("All tasks");
          await verifyCounts(5);
          search("no matches");
          await verifyCounts(0);
          post("!counts-ok");
        }
        const nav = document.querySelectorAll<HTMLButtonElement>(
          "aside button[title]",
        );
        let pages = 0;
        for (const button of nav) {
          if (button.title === "Show widget") continue;
          button.click();
          await invoke("load");
          if (!button.classList.contains("active"))
            throw Error("Page failed " + button.title);
          pages++;
        }
        if (pages < 13) throw Error("Incomplete navigation");
        if (!(await invoke<string[]>("monitors")).length)
          throw Error("No display");
        if (
          !(await invoke("startup", { enabled: true })) ||
          (await invoke("startup", { enabled: false }))
        )
          throw Error("Startup simulation failed");
      }
      post("!ready");
    }
  });
}
