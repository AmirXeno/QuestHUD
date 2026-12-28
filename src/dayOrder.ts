import type { Task } from "./model.svelte";

export const orderKey = (day: string) => "layout:day-order:" + day;

function edge(task: Task) {
  const title = task.title.trim();
  if (/^شروع روز(?:\s*•|$)/u.test(title)) return -1;
  if (/^پایان روز(?:\s*•|$)/u.test(title)) return 1;
  return 0;
}

// Input is in Board order. Keep saved positions across filters and insert
// newly scheduled work before any trailing end-of-day tasks.
export function dayOrder(tasks: Task[], saved: unknown): Task[] {
  const remaining = new Map(tasks.map((t) => [t.id, t]));
  const ordered: Task[] = [];
  if (Array.isArray(saved)) {
    for (const id of saved) {
      const t = remaining.get(id);
      if (t) {
        ordered.push(t);
        remaining.delete(id);
      }
    }
  }
  const fresh = [...remaining.values()];
  let split = ordered.length;
  while (split && edge(ordered[split - 1]) === 1) split--;
  return [
    ...fresh.filter((t) => edge(t) < 0),
    ...ordered.slice(0, split),
    ...fresh.filter((t) => !edge(t)),
    ...ordered.slice(split),
    ...fresh.filter((t) => edge(t) > 0),
  ];
}

export function swapDay(tasks: Task[], a: string, b: string) {
  return tasks.map((t) => (t.id === a ? b : t.id === b ? a : t.id));
}
