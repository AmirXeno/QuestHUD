<script lang="ts">
  import { model, send, type Task } from "./model.svelte";
  import { orderKey, swapDay } from "./dayOrder";

  let {
    day,
    task,
    ordered,
    visible,
  }: {
    day: string;
    task: Task;
    ordered: Task[];
    visible: Task[];
  } = $props();
  let index = $derived(visible.findIndex((t) => t.id === task.id));

  function move(step: number) {
    const other = visible[index + step];
    if (index < 0 || !other) return;
    void send(
      {
        type: "put",
        key: orderKey(day),
        value: { ids: swapDay(ordered, task.id, other.id) },
      },
      model.rev,
    );
  }
</script>

{#if index >= 0 && visible.length > 1}
  <div class="day-order">
    <button
      title="Move up"
      aria-label={"Move up " + task.title}
      disabled={model.busy || index === 0}
      onclick={() => move(-1)}
    >
      ↑
    </button>
    <button
      title="Move down"
      aria-label={"Move down " + task.title}
      disabled={model.busy || index === visible.length - 1}
      onclick={() => move(1)}
    >
      ↓
    </button>
  </div>
{/if}

<style>
  .day-order {
    display: grid;
    flex: none;
  }
  .day-order button {
    padding: 1px 6px;
    line-height: 18px;
  }
</style>
