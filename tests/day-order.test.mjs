import test from "node:test";
import assert from "node:assert/strict";
import { dayOrder, orderKey, swapDay } from "../src/dayOrder.ts";

const tasks = ["A", "پایان روز • مرور", "B", "شروع روز • برنامه", "C"].map(
  (title, i) => ({ id: "task:" + i, title }),
);
const ids = (rows) => rows.map((t) => t.id);
test("day boundaries leave Board order intact and manual changes win", () => {
  const ordered = dayOrder(tasks);
  assert.deepEqual(
    ids(ordered),
    [3, 0, 2, 4, 1].map((i) => tasks[i].id),
  );
  const saved = swapDay(ordered, "task:3", "task:0");
  assert.deepEqual(ids(dayOrder(tasks, saved)), saved);
  assert.equal(tasks[0].title, "A");
  assert.notEqual(orderKey("2026-01-01"), orderKey("2026-01-02"));
});
test("filtered swap preserves hidden slots, appends new work before closing", () => {
  const saved = swapDay(dayOrder(tasks), "task:0", "task:4");
  const next = dayOrder(
    [...tasks, { id: "new", title: "Work" }],
    [...saved, "stale", saved[0]],
  );
  assert.deepEqual(ids(next), [
    "task:3",
    "task:4",
    "task:2",
    "task:0",
    "new",
    "task:1",
  ]);
});
