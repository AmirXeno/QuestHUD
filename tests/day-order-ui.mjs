import { chromium } from "playwright";
import { preview } from "vite";
import assert from "node:assert/strict";

const browser = await chromium.launch({
  executablePath: process.env.QUESTHUD_TEST_CHROMIUM || undefined,
});
const server = await preview({ preview: { host: "127.0.0.1", port: 0 } });
try {
  const ctx = await browser.newContext();
  await ctx.addInitScript(() => {
    const day = new Date().toLocaleDateString("sv-SE");
    const tomorrow = new Date();
    tomorrow.setDate(tomorrow.getDate() + 1);
    const next = tomorrow.toLocaleDateString("sv-SE");
    const rows = {
      "layout:default": { layout: "Fusion" },
      "prefs:general": { boundary: 0 },
    };
    ["A", "پایان روز • مرور", "B", "شروع روز • برنامه"].forEach((title, i) => {
      rows["t:" + i] = { title, created: i, board: "main", column: "Ready" };
      rows["a:" + next + ":" + i] = { day: next, task: String(i), minutes: 15 };
      rows["a:" + day + ":" + i] = { day, task: String(i), minutes: 15 };
    });
    let callback;
    window.isTauri = true;
    window.__TAURI_INTERNALS__ = {
      transformCallback: (f) => f,
      invoke: async (cmd, args) => {
        if (cmd === "plugin:event|listen" && args.event === "change")
          callback = args.handler;
        if (cmd === "pending_reviews") return [];
        const state = JSON.parse(localStorage.state || "null") || {
          rev: 1,
          rows,
        };
        if (cmd === "load") return state;
        if (cmd === "dispatch") {
          const { action, rev } = args.request;
          if (rev !== state.rev || !action.key?.startsWith("layout:day-order:"))
            throw Error("Unexpected write");
          state.rows[action.key] = action.value;
          state.rev++;
          localStorage.state = JSON.stringify(state);
          return state;
        }
      },
    };
    addEventListener("storage", (e) =>
      callback({ payload: JSON.parse(e.newValue) }),
    );
  });
  const p = await ctx.newPage(),
    widget = await ctx.newPage();
  const url = server.resolvedUrls.local[0];
  const errors = [];
  for (const view of [p, widget]) {
    view.on("pageerror", (e) => errors.push(e.message));
    view.setDefaultTimeout(4500);
  }
  await widget.setViewportSize({ width: 320, height: 550 });
  await p.goto(url);
  await widget.goto(url + "?widget");
  async function check(view, expected) {
    await view.waitForFunction(
      (expected) =>
        [...document.querySelectorAll("article .taskname")]
          .map((b) => (b.querySelector("strong") || b).textContent.trim())
          .join("|") === expected,
      expected,
    );
  }
  const start = "شروع روز • برنامه",
    end = "پایان روز • مرور";
  await check(p, [start, "A", "B", end].join("|"));
  await p.getByLabel("Move down A", { exact: true }).click();
  await check(widget, [start, "B", "A", end].join("|"));
  await widget.getByLabel("Move up A", { exact: true }).click();
  await check(p, [start, "A", "B", end].join("|"));
  await p.locator('aside [title="Calendar"]').click();
  await p.getByLabel("Move up B", { exact: true }).click();
  await check(widget, [start, "B", "A", end].join("|"));
  const tomorrow = await p.evaluate(() => {
    const d = new Date();
    d.setDate(d.getDate() + 1);
    return d.toLocaleDateString("sv-SE");
  });
  await p.getByRole("button", { name: tomorrow, exact: true }).click();
  await check(p, [start, "A", "B", end].join("|"));
  await p.getByLabel("Move up A", { exact: true }).click();
  await check(p, ["A", start, "B", end].join("|"));
  await check(widget, [start, "B", "A", end].join("|"));
  await p.reload();
  await check(p, [start, "B", "A", end].join("|"));
  await p.locator('aside [title="Board"]').click();
  await check(p, ["A", end, "B", start].join("|"));
  assert.deepEqual(errors, []);
  console.log("PASS Today, widget, Calendar, reload and Board isolation");
} finally {
  await browser.close();
  await server.close();
}
