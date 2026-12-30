# QuestHUD Blood Native handoff

**Checkpoint · 31 December 2026 · Windows x64 · experimental/blood-backend**

**Decision.** Keep Rust/Tauri 0.4.3 as the daily application. Blood Native is the chosen experiment. The owner deferred full migration until the toolchain and implementation mature. Keep the two profiles independent, leave preview sync disconnected and wait for a new decision before any cutover. An Android port is [planned](ANDROID.md). No APK has been built.

**First task on resumption.** Reproduce the 30-day capacity slowdown with a synthetic, routine-heavy dataset. Measure projection cost before changing the runtime or scheduler. On identical records the Blood CLI took 200.39 ms median against 24.58 ms for the reference. With both widgets visible the measured private RAM saving was only 3.60 MiB. The small ZIP alone is insufficient reason to switch.

## Resume from GitHub

The [Windows x64 prerelease](https://github.com/AmirXeno/QuestHUD/releases/tag/blood-native-v0.4.3-preview.1) is an unsigned, manual evaluation package. Use the tag to reproduce this checkpoint. Use the branch for continued work.

From an existing Blood worktree, confirm the branch and inspect local changes before pulling. If the checkout is dirty or has diverged, preserve local work and review the difference before proceeding.

```powershell
git status --short --branch
git fetch origin experimental/blood-backend --tags
git log --oneline --left-right HEAD...origin/experimental/blood-backend
git pull --ff-only origin experimental/blood-backend
```

For a fresh checkout, run `git clone --branch experimental/blood-backend https://github.com/AmirXeno/QuestHUD.git QuestHUD-Blood` into an unused directory. Build and test with disposable data as described below. Personal profiles and raw benchmark artifacts stay local.

## Find the right code

| Commit | What it establishes |
|---|---|
| `5022ad5` | Rust/Tauri 0.4.3 baseline. Use this commit for historical comparisons even if main moves. |
| `d6a132d` | Three-host comparison in [lab](lab/README.md). This is a limited UI and engine fixture. |
| `7a830b0` | Full Svelte preview, Blood domain, Windows adapters, Missed behavior, recovery and packaging. |
| `0697cbc` | Transparent widget, frameless client area, resize handling and Windows smoke checks. Last runtime change at this checkpoint. |

Start with [AGENTS.md](AGENTS.md), [preview build instructions](README.md), [verification evidence](VALIDATION.md) and [recovery](RECOVERY.md). The Rust conventions in [CLAUDE.md](CLAUDE.md) apply to the retained reference. The Blood preview has a separate build. Do not run the production release workflow to build this experiment.

| Area | Entry points and responsibilities |
|---|---|
| Windows shell | [webview.cpp](native/windows/webview.cpp) and [shell.h](native/windows/shell.h) own the main window, widget, reminder, tray, DPI, placement and message pump. |
| Svelte | [ui.mjs](native/ui.mjs) builds the existing Svelte screens and aliases the Tauri imports to [bridge.ts](native/bridge.ts). [model.svelte.ts](src/model.svelte.ts) applies revisioned updates. |
| Ownership | [main.blood](native/engine/main.blood), [store.blood](native/engine/store.blood) and [io.c](native/engine/io.c) handle SQLite, writer lock, transactions, revision checks, idempotent operations and recovery. |
| Daily workflows | [domain](native/engine/domain.blood), [timer](native/engine/timer.blood), [reviews](native/engine/reviews.blood) and [routines](native/engine/routines.blood) implement actions and recurrence. |
| Forecasting | [queries](native/engine/queries.blood) builds Unfinished and calendar projections. [smart](native/engine/smart.blood) proposes moves. [transfer](native/engine/transfer.blood) validates and commits the batch. Compare [Rust queries](src-tauri/src/unfinished.rs) and [Rust scheduler](src-tauri/src/smart.rs). |
| Services | [connections](native/engine/connections.blood), [migration](native/engine/migration.blood), [cloud](native/engine/cloud.blood), [files.h](native/engine/files.h) and [platform.h](native/engine/platform.h) cover reminders, archives, v4 conversion and the vault. [Updater](native/windows/update.ps1) is specific to Blood. |

## Data and behavior to protect

- The stable profile is `%LOCALAPPDATA%\local.questhud.next`. The preview uses `%LOCALAPPDATA%\local.questhud.blood.preview`. The preview may already contain a **private copy of real data**. Do not use either profile for benchmarks, commit its contents, upload it, clear it or point a lab worker at it. Use a new marked directory under `artifacts/runs/` for each test. Never export credential material.
- A read-only SQLite online backup captured committed WAL data while the original remained open. All five tables matched at copy time. No sync checkpoints were present. The profiles can diverge afterwards. No automatic reconciliation is intended. Before another trial use the [snapshot and recovery guide](native/README.md). Never copy just the live SQLite file while a writer is active.
- Preserve SQLite schema 1, protocol 1, UTF-8, operation IDs, expected revision, one writer, atomic history and post-commit broadcasts. Keep the CLI read-only except for explicit offline apply. Preview must leave records, events and revision unchanged. No optimistic partial edits.
- **Missed** displays the existing value `notDone`. A draft contributes no new scheduling eligibility. A previously overdue task stays eligible on its own merits. Submitting today's Missed outcome immediately puts an open regular task in Unfinished. Its first automatic destination is tomorrow in tracking-day time, even before the default 04:00 boundary. Exclude active timers and already-booked future dates. Retain the source day with `reviewedMove` on same-day transfers, review history, original deadline and logged time.
- **Skipped** leaves an open task available for manual planning and excludes it from Smart Schedule. Skipping a whole review is distinct. Routines retain their recurrence. Reopening a review must preserve history. Split parts move together or all roll back. Keep Today ordering by date separate from Board rank.
- The widget originally composited 50% CSS opacity against opaque white. Windows now enables DWM transparency, sets the widget WebView background alpha to zero and removes the non-client inset. The app applies opacity once. At 150% scaling, both client and outer window were 568 × 734 px. A black/white backing test measured 49.8% opacity at a 50% setting. Keep the controller alpha and frame assertions when updating the SDK.

## Evidence and limitations

### Paired desktop comparison

The two open installations had equal record contents at the start and end of each measurement. These local runs used Windows 11 and 20 logical processors. Each tree had one owner and eight WebView2 descendants. Each resource window lasted 60 seconds with 61 observations. USS is private resident memory. Private commit is a separate allocation measure. CPU is aggregate user plus kernel time as a percentage of the whole machine.

| Window state | Next USS median MiB | Blood USS median MiB | Next CPU | Blood CPU |
|---|---:|---:|---:|---:|
| Both widgets hidden, before fix | 139.39 | 134.90 | 0.0352% | 0.0651% |
| Both widgets visible, after fix | 134.52 | 130.92 | 0.0052% | 0.0417% |

With widgets visible, private commit medians were 435.62 versus 362.06 MiB. The stable display was at 100% and Blood at 150%. The processes had different warm-up times. Treat the small RAM difference and low absolute CPU readings as observations. The two windows cannot isolate the cost of the widget fix.

The timing comparison used two warm-ups and 24 measured calls per operation and executable, alternating order. Values are milliseconds including child process startup, read, computation and response through `--questhud-json`. Rendering is outside this measurement. The widget-only fix came afterwards. The checks compared task IDs or daily booking, capacity, time off and agenda IDs where available. Exact equality of every returned field remains unverified.

| Read-only operation | Next p50 | Blood p50 | Next p95 | Blood p95 | Blood / Next p50 |
|---|---:|---:|---:|---:|---:|
| Task list | 20.05 | 18.45 | 22.66 | 25.99 | 0.92× |
| Unfinished | 18.77 | 21.91 | 20.62 | 23.29 | 1.17× |
| Agenda, 7 days | 20.57 | 58.22 | 24.33 | 65.27 | 2.83× |
| Unfinished view, 8 days | 20.94 | 68.52 | 29.71 | 79.16 | 3.27× |
| Capacity, 30 days | 24.58 | 200.39 | 26.37 | 211.13 | 8.15× |

### Other baselines

The [three-host lab](lab/report/index.html) ran 18 UI trials and 24 scale workloads with 24,000 edits. Cold and warm medians each have three samples per host. The smaller shared Svelte fixture acknowledged updates after a UI tick. The widget column measures local cross-window acknowledgement, unrelated to cloud sync.

| Lab host | Cold / warm ms | USS MiB | Create p50 / p99 ms | Toggle p50 / p99 ms | Widget p50 / p99 ms |
|---|---:|---:|---:|---:|---:|
| Rust + Tauri | 502.7 / 527.3 | 115.0 | 1.5 / 7.0 | 1.5 / 2.6 | 2.2 / 4.4 |
| Blood sidecar + Tauri | 554.2 / 537.6 | 116.9 | 1.9 / 10.6 | 1.7 / 2.9 | 2.5 / 4.4 |
| Blood Native | 346.5 / 336.1 | 98.6 | 1.0 / 7.2 | 0.8 / 2.3 | 0.9 / 2.6 |

The owner accepted the lab p99 trade-off for personal use. Keep recording tails. Separate host overhead, SQL strategy and SQLite implementation from language effects. At 50,000 tasks with five years of synthetic history, lab edit p99 was 0.710 ms for Rust and 0.870 ms for Blood Native.

The [full preview benchmark](native/tests/measure.py) used a persistent pipe and 50 reviewed tasks. At 10,000 tasks, edit p50/p95/p99 were 0.716/0.985/1.170 ms. Median load, Unfinished view and ten-task proposal were 28.08, 37.54 and 38.63 ms. Only ten samples were collected per heavy query. This fixture did not seed active routine templates. See [all sizes](VALIDATION.md). Do not compare these numbers directly to one-shot CLI times.

The earlier engine-only eight-hour run was **in progress** at 25,286 seconds, 422 samples and a 60.3 s maximum gap. Run `python lab/verify.py --soak` if the local evidence exists. Exit 2 means still running. Verify completion, continuity and memory trend before claiming a pass. Never rebuild running workers. Even a pass covers only the three lab engines.

Local evidence, when retained, lives under the ignored `artifacts/` directory in `live-report.html`, `live-reads.csv`, `live-resources.csv`, `preview-timings.json`, `results.zip` and `soak.json`. This handoff retains the summaries independently of that directory.

### Package footprint

The tested unsigned Windows ZIP was 686,650 bytes. The nine extracted files totalled 1,501,767 bytes. The Blood EXE was 493,056 bytes, the host DLL 440,832, libsodium 349,184 and the bundled UI 202,685. The ZIP excludes the system WebView2 Runtime, Windows SQLite, profile, cache and backups. Distribute the complete archive. Its SHA-256 at this checkpoint was `C6CE4B11981B17B921B2B40F814AC8BEBCF75008CCE86A1A556364A1E7D5E9A9`. A fresh build may produce a different digest.

## Priorities for the next agent

1. **P0 · Establish a reproducible regression test.** Extend [measure.py](native/tests/measure.py) with active habit, independent, consolidate and after-completion routines, missed dates, time off, DST and boundary cases. Compare 0, 20 and 100 routines over 1, 7, 8, 30 and 90 days. Use the same generated rows, clock, machine, display scale and power mode. Measure CLI and persistent engine separately. Capture p50/p95, CPU time, statement counts, rows visited and peak USS. Use more samples before interpreting p99.
2. **P1 · Reduce calendar work first.** Trace `assistant → query → calendar → generate → generate_range`. The CLI clones SQLite for projections. Each projected date enumerates routines. Each range currently queries open tasks even for policies that do not use pending work. JSON helpers also prepare many SQLite statements. These are hypotheses to profile. First try restricting the pending-task lookup to after and consolidate. Then measure preloading active routines, time off and pending tasks once per request. Preserve date order and update pending state as simulated occurrences appear. Calling generate only on the last day would skip intermediate habits. Keep projection rollback on both success and failure.
3. **P1 · Verify correctness before celebrating speed.** Differential-test daily IDs, booked minutes, capacity, major-task counts, time off, forecasts and resulting moves against the reference, allowing the agreed Missed change. Cover reopened reviews, timer exclusion, duplicate appointments, ordering and atomic split failure. Verify no persistent writes during forecasts. Proposed first performance target is at least a 50% reduction in 30-day median on a matched fixture, with no material p95 regression for tasks, edits or short forecasts. The owner retains the release decision.
4. **P2 · Profile scheduling and idle work independently.** Measure `unfinished`, `propose` and calendar separately before caching. Inspect the one-second pulse and minute maintenance under no timer, active countdown and multiple timers. Check main and widget revision convergence after sleep and resume. Repeat several longer runs after warm-up. Keep durable commits and timer recovery intact.
5. **P2 · Finish desktop and recovery validation.** Physically test edge resizing, dragging, compact mode, click-through and tray unlock, mixed DPI, missing displays, notifications, snooze and Windows sign-in. Run a full-preview soak and verify a cold restore after forced termination. Confirm no orphaned WebViews. The original lab soak cannot close this item.
6. **P3 · Validate optional services on isolated infrastructure.** Simulated vault tests passed for wrong key, divergence, rollback and network failure. Live Supabase, Windows credential persistence and refresh still require an isolated rehearsal. Invalid update signatures were rejected and ZIP layout checked. Successful signed install, interruption, rollback and clean-PC installation remain open. Check version constants and update channel rules in [RELEASING.md](RELEASING.md). Keep production signing and credentials out of this experiment.
7. **Future Android work.** Validate Blood runtime and FFI on arm64 with the NDK before assuming reuse. Keep protocol, SQLite fixtures and Svelte interaction semantics portable. Follow [ANDROID.md](ANDROID.md) for platform replacements and acceptance tests.

## Rebuild and verify

Use Windows 11 x64, PowerShell 7, Windows SDK and MSVC linker, LLVM, Blood 0.0.26, Node/npm, Python 3 and WebView2. The build pins WebView2 SDK 1.0.3537.50 and libsodium 1.0.20. Check the SQLite runtime for ordered JSON aggregates. The reference needs Rust/Cargo. Record tool versions and rerun the unchanged baseline before trying a newer Blood compiler or revising the implementation.

Use a clean experimental worktree. If the branch exists locally without a checkout, run `git worktree add ../QuestHUD-Blood experimental/blood-backend` from the stable repository. Check `git worktree list` first. Quit the preview via its tray before replacing loaded files. The commands below are for the experimental root.

```powershell
git status --short --branch
git log -4 --oneline
npm ci
npm test
npm run build
cargo test --locked --manifest-path src-tauri/Cargo.toml
./native/build.ps1
python -X utf8 native/tests/engine.py
python -X utf8 native/tests/workflows.py
python -X utf8 native/tests/records.py
python -X utf8 native/tests/sync.py
python -X utf8 native/tests/gui.py
python -X utf8 native/tests/measure.py
./native/package.ps1
python -X utf8 native/tests/gui.py --package
```

The native build includes Blood check, native tests and lint. Prior results included two Blood transaction tests, nine Node tests, 37 Rust passes with two ignored, and zero Svelte diagnostics. The GUI smoke exercised three windows and 84 appearance states. The workflow test only checks Rust → Blood → Rust snapshot equality if `artifacts/reference.exe` exists. Build it via [lab/build.ps1](lab/build.ps1) in a separate clean checkout or after the lab workers exit. Confirm the explicit round-trip PASS line. The lab build sets its own environment, so run it in a separate PowerShell process.

Keep changes small. Attach before/after distributions, fixture parameters, a correctness diff and remaining uncertainties to the next commit. Review [the acceptance matrix](lab/coverage.md) and update [VALIDATION.md](VALIDATION.md) after each verified milestone.
