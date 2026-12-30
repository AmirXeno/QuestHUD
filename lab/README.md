# QuestHUD Windows lab · phases 0–3

Local experiment from QuestHUD Next 0.4.3 (`5022ad5`). The user subsequently chose [Blood Native](../native/README.md). This directory retains the original comparison. The lab has no cutover, release signing or production synchronization. The separate Native preview is documented in the [handoff](../BLOOD-HANDOFF.md).

[Open the offline report](report/index.html) in a browser. The report embeds the measured foreground summaries. The raw links and endurance plot use local files produced by the commands below.

## What runs

| Choice | Desktop | Engine | Files under artifacts |
|---|---|---|---|
| rust | Tauri | Original Rust domain + store + assistant modules compiled into the lab | reference.exe |
| tauri | Tauri | Persistent Blood process over newline-delimited UTF-8 JSON | sidecar.exe and core.exe |
| native | Win32 + WebView2 | Blood EXE with a Win32 transport DLL in the same process | core.exe, qh-webview.dll and ui/index.html |

All three use the same Svelte comparison surface. It presents up to the latest 80 visible task rows, not the full product. Add a task, edit its title and leave the field, toggle completion, run independent stopwatches, pause or resume them and move a task to Trash. The widget and main window exchange committed revisions. Use the tray to unlock the widget or quit. Closing the main lab window exits. An interrupted timer returns as a recovery record on startup. The prototypes have no sync, updater, startup registration, production profile lookup or production credentials.

Blood in `blood/core.blood` owns the SQL, validation, transaction, revision, deduplication and timer state for the exercised subset. The C adapter in `blood/io.c` binds WinSQLite, Windows clock, locking, stdin/stdout and the optional DLL. The C++ DLL in `native/webview.cpp` handles windows, WebView2 callbacks, tray and transport. Native has no Rust binary. The Tauri wrapper in `../src-tauri/lab.rs` has the reference implementation behind the baseline feature. A readiness handshake prevents the wrapper from reporting success on a failed Blood open. The ordinary QuestHUD target continues to use its original entry point.

## Build and run

Use Windows x64, PowerShell 7, MSVC 2022 Build Tools with Windows SDK, LLVM Clang/clang-cl and lld-link, Blood 0.0.26, Rust with Cargo, Node with npm, Python 3 and installed WebView2 Runtime. In the experimental checkout run the following from the repository root. The build downloads the pinned Microsoft.Web.WebView2 SDK, checks its package hash and uses a local copy of psutil 7.2.2 under artifacts. The Blood cache is one directory above the checkout.

```powershell
pwsh -File lab/build.ps1
pwsh -File lab/launch.ps1 native
pwsh -File lab/launch.ps1 tauri
pwsh -File lab/launch.ps1 rust
```

Each launch uses its own `artifacts/runs/<mode>-manual`. Pass `-Profile second` to start a new sandbox. Both executables require a marked lab directory and reject a normal launch elsewhere. Never copy a real database, credentials, or WebView profile here. Do not start the production executable to run these tests. Do not replace a binary while a lab process is active. To start over, quit the lab and use a new profile name. The stable app requires no rollback.

## Verification

```powershell
npm test
npm run build
cargo test --locked --manifest-path src-tauri/Cargo.toml
python -X utf8 lab/engine.py
python -X utf8 lab/engine.py scale
python -X utf8 lab/windows.py
python -X utf8 lab/report.py
node lab/check-report.mjs
python lab/verify.py
python -X utf8 lab/soak.py
python lab/verify.py --soak
```

The build also runs Blood native tests, check, lint and build. Run `windows.py` in an interactive Windows session, with no other lab windows. It launches only the marked profiles and exits each host by closing its own main window. The application measures its own Svelte updates; there is no browser debugger or external page control. The stable desktop tests target the production UI and are not interchangeable with these lab tests.

- `engine.py` exercises both directions of SQLite schema-1 interchange, active-writer exclusion, duplicate and stale operations, UTF-8, concurrent read-only protocol 1 tasks/detail queries, recovery after termination with queued writes and rollback on a failing event insert. The protocol is a subset. The lab rejects unsupported actions. It does not import user histories.
- `engine.py scale` creates disposable seeds for 100, 1,000, 10,000 and 50,000 tasks, each with 365 or 1,825 synthetic review and session pairs. Each sample includes a full-load warmup, three full reads, 100 detail reads, 1,000 confirmed edits, relaunch and SQLite integrity verification. The timer wraps IPC through receipt of a full response line. Detail in the original assistant first reads the entire dataset. Blood uses a direct key lookup. This is a query-plan difference. Windows SQLite and Rust's bundled SQLite also differ.
- `windows.py` rotates host order over three rounds. Each fresh WebView2 directory is followed by a relaunch with the previous 32 tasks and two paused timers. The OS file cache is not flushed. Each run creates or updates 32 task records, toggles a task 100 times, starts and pauses two timers, toggles the widget input mode and checks the final revision. On a relaunch those 32 writes update existing keys. Times run through Svelte tick, not screen presentation. Sync includes a widget acknowledgement. CPU samples use one core as 100%. The five-second post-work window can include WebView startup cleanup. Private committed memory differs from physical unique set size. Sampled peaks can miss short spikes. Processes include the launcher's console descendants. The post-exit check looks at the final set of PIDs after 600 ms.
- The eight-hour soak runs the three engines without rendering WebViews, in parallel, once per minute. Do not start a second soak while one is running. It atomically publishes `artifacts/soak.json` and `lab/report/soak.js`. Refresh the report to see updates. To stop early, create `artifacts/stop-soak` and wait up to one minute. Before a new run, archive previous evidence and clear that sentinel. Sleep or shutdown can interrupt the time series. Inspect timestamps, status, sample count and gaps before concluding. A stopped or interrupted run does not pass.
- Raw local outputs are in `artifacts/results` and `artifacts/results.zip`. Build durations reflect cached dependencies and varying host load. The reference/sidecar section includes Cargo build and link. The native section includes the DLL and Blood. Svelte, SDK download and prerequisites are shared. Do not interpret these as clean build speed.
- If the webview fails to appear, check the per-run stderr.log, error.txt, installed Runtime, SDK and the location of ui/index.html. A second writer must fail. Never bypass writer.lock. For a sidecar startup error, verify the core executable and schema, then retry with a fresh lab profile. The release channel is unrelated.

## Acceptance and next steps

See [coverage](coverage.md) and [validation](../VALIDATION.md). Both candidates must pass data correctness before comparing stability (30%), resources (25%), responsiveness (20%), maintainability (15%) and Rust independence (10%). Performance alone does not choose the host. The dashboard allows the reviewer to supply ratings without inventing a stability score from a short run. Stop here until the user chooses the architecture.
