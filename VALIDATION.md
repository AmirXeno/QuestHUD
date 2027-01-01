# Windows integration checks for 0.4.5

The two applications share Svelte pages. Rust uses Tauri for Windows integration. Blood uses the native WebView2 host. Run `python -X utf8 native/tests/windows_contract.py` after building Blood to compare the tray labels and order with Rust and check routing of the current frontend commands. Run `python -X utf8 native/tests/gui.py --package` on a desktop after packaging for the disposable widget tests. The tests cover native menu creation, click-through state, menu background and selection colors, movement to attached displays, reset after folding, theme changes and navigation.

The source check detects missing entry points. End-to-end behavior still needs separate testing, especially shell restarts, physical mixed-DPI display changes, live notifications, high contrast and signed updates. The data directories, startup registrations, notification APIs and release assets remain intentionally independent.

# Board and All tasks counts · 1 January 2027

The current unsigned Windows archive is `artifacts/QuestHUD-Blood-win-x64.zip` (669,418 bytes, SHA-256 `4A4C5E75303A26898D558F67A4B00F38EF37A43C2A4BEA70ABA8D03FFA8C6DD0`). Only the UI bundle changed. The native engine, host and SQLite schema are unchanged. Quit the preview from the tray and reopen it to load the updated HTML.

The sidebar and page headings count visible Board cards and All tasks rows. Board columns show their individual counts, including zero. Completed cards appear in the last column. Inbox cards contribute to All tasks and stay off the board. The staged and extracted GUI tests checked these totals against rendered cards, including hidden historical habits, archived rows, searching, switching boards and adding a task. All 84 appearance checks, nine Node tests and the Svelte build passed. Tests used disposable records.

# Windows title bar and comparison with main · 1 January 2027

The title-bar build used `artifacts/next/QuestHUD-Blood.exe`. Its nine-file archive before the counts update was 668,696 bytes, SHA-256 `8C2CC92BF6D500C07F7FAB7F77B56A957EFA227BBDCEDC4ABE4D6AB78D4888B0`. The earlier candidate described below remains in its own folder.

## Window behavior

The Windows host previously configured the widget alone. It now sets native caption and text colors before showing the main window, follows changes to the main workspace's light class and defers to Windows under high contrast. A visible marked test window measured #202020 in dark mode and #FAFAFA in light mode at four caption positions using PrintWindow. Hidden window captures returned zeros. The GUI tests on the build and extracted ZIP require Windows to accept both modes while retaining the widget transparency and frame checks. High contrast still needs a separate desktop trial.

## Paired observations

The stable checkout was Rust/Tauri 0.4.3 at `5022ad5`. Its Rust source and lockfile matched the retained reference. Both applications used marked synthetic databases, the same machine and 24 observations after two warm-ups. Times are milliseconds. Desktop tests clicked from Today to Unfinished Tasks and waited for all ten expected rows and layout. The Rust UI trial used the stable frontend with measurement code and an optimized Rust build with test profile support. Blood used the Windows test host. Hidden windows ran sequentially. The [CLI tests](native/tests/compare_main.py) used a release Rust executable, alternated order, included startup, compared results and verified unchanged database contents. The 90-day CLI test overlapped other work on this machine.

| Workload | Rust median | Blood median | Rust p95 | Blood p95 |
|---|---:|---:|---:|---:|
| Desktop, 100 routines | 143.20 | 11.55 | 192.40 | 12.80 |
| Desktop, 20 routines and 10,000 prior time entries | 44.15 | 16.55 | 49.00 | 17.70 |
| CLI 30-day capacity, 20 routines | 124.60 | 23.22 | 134.05 | 33.69 |
| CLI 30-day capacity, 100 routines | 857.98 | 25.71 | 882.38 | 32.41 |
| CLI 90-day capacity, 100 routines | 7,351.83 | 42.95 | 8,370.07 | 54.78 |
| CLI agenda, 7 days, 100 routines | 118.31 | 20.22 | 128.49 | 29.92 |
| CLI Smart Schedule, 100 routines | 143.87 | 24.61 | 149.18 | 35.99 |
| CLI Unfinished list, 100 routines | 19.29 | 19.37 | 27.49 | 23.36 |
| CLI task list, 100 routines | 19.66 | 17.54 | 26.56 | 27.74 |

The visible Blood trial with 100 routines measured 9.05 ms median through layout and 12.05 ms through the second animation frame callback, with p95 of 11.0 and 13.0 ms. Actual monitor presentation latency remains unmeasured. Ten short post-navigation samples showed process-tree private resident medians of 204.21 MiB for Rust and 118.34 MiB for Blood on the hidden 100-routine fixture. The hosts had ten and nine processes respectively. Test-mode configuration, timing, window visibility and WebView lifetime make those numbers unsuitable for predicting steady-state visible desktop RAM.

The [large read test](native/tests/large_reads.py) alternated 40 calls per engine on 10,000 tasks and 9,800 time entries, comparing the earlier Blood candidate to this build. It measured the pipe through reply receipt before client parsing. Task-list p50/p95 fell from 57.73/69.43 to 47.29/57.60 ms. Unfinished view fell from 56.96/69.37 to 21.88/30.82 ms. Full load stayed close at 15.15/16.50 versus 15.67/16.82 ms. The task lists, views, project and routine lists and snapshots matched. Short CLI tails varied. With 20 routines the task-list p95 was 26.37 ms for Rust versus 32.98 for Blood.

The final build passed Blood check, two transaction tests, lint with advisory notes, nine Node tests, Svelte checks, 37 Rust tests with two ignored, the 39-query matrix, 96 schedule comparisons, engine and workflow checks, the Rust snapshot round trip, restore, simulated sync and staged and archived GUI smoke tests. No personal data or live sync was used. [Build and rerun](README.md#compare-forecasts-and-navigation).

# Blood Native candidate · 1 January 2027

The local Windows x64 candidate uses Blood 0.0.29 (`1d5852f2`, store `0a10e4f8`) and the bundled skill. The [installer](native/toolchain.ps1) checked the official ZIP against SHA-256 `D171EC135CCFFC0EF69A218C25BCB349578775AD614ADC26799CBC832D1388BB`. The comparison used the same compiler for unmodified `9ba1a2d` and the rewrite, with separate marked databases under `artifacts/runs`. See [reproduction commands](README.md#compare-forecasts-and-navigation). No installed profile, live account or signing key was used.

## What changed for the user

[Navigation](native/tests/navigation.py) runs the same HTML and Windows host with each engine in turn. Each hidden main WebView clicks from Today to Unfinished Tasks, waits for ten matching task rows and reads the last row's width to force layout. The widget and reminder WebViews also initialize. Each result includes 24 trips after two warm-ups. It excludes startup and physical display repaint.

| Active routines | Old median ms | New median ms | Old p95 ms | New p95 ms |
|---:|---:|---:|---:|---:|
| 20 | 35.85 | 10.75 | 38.90 | 12.60 |
| 100 | 211.20 | 14.05 | 286.20 | 16.80 |

## Forecasts and scheduling

The [paired benchmark](native/tests/forecast.py) starts with 200 ordinary tasks, 30 appointments, overlapping days off, one paused template and 0, 20 or 100 active templates across four policies and five recurrence rules. Some already have pending work. Normal startup recovery runs before comparison. Persistent owners use equivalent snapshots. Both one-shot CLIs read the same database. The tracking boundary stays away from rollover. Each pair alternates order, with two warm-ups and 24 timed calls per executable. All values below are milliseconds. The CLI includes process startup. The pipe measures requests through the parsed response. Neither includes rendering.

| Query | Routines | Pipe median, old → new | Pipe p95, old → new | CLI median, old → new | CLI p95, old → new |
|---|---:|---:|---:|---:|---:|
| Capacity 30 days | 0 | 10.23 → 1.18 | 11.92 → 1.49 | 23.56 → 18.81 | 37.42 → 30.58 |
| Capacity 30 days | 20 | 172.58 → 3.08 | 192.93 → 4.30 | 157.93 → 20.99 | 165.44 → 27.82 |
| Capacity 30 days | 100 | 1,576.00 → 13.53 | 1,916.01 → 16.33 | 1,079.94 → 28.53 | 1,139.39 → 33.28 |
| Capacity 1 day | 100 | 2.25 → 0.96 | 2.82 → 1.22 | 19.02 → 19.45 | 24.03 → 26.37 |
| Capacity 7 days | 100 | 136.26 → 2.53 | 218.45 → 3.84 | 163.26 → 22.05 | 184.78 → 30.45 |
| Capacity 8 days | 100 | 206.06 → 2.95 | 245.05 → 4.23 | 186.52 → 22.85 | 208.50 → 35.05 |
| Agenda 7 days | 100 | 156.72 → 3.07 | 203.80 → 4.07 | 154.23 → 21.87 | 162.39 → 32.90 |
| Unfinished view 8 days | 100 | 203.17 → 5.40 | 257.83 → 7.61 | 183.23 → 24.67 | 198.22 → 34.65 |
| Balanced proposal, 10 tasks | 100 | 227.69 → 7.19 | 276.74 → 9.97 | 180.34 → 24.62 | 194.06 → 26.62 |
| Unfinished list | 100 | 4.08 → 2.71 | 5.38 → 3.43 | 21.54 → 21.05 | 34.69 → 22.78 |

The routine-heavy 30-day cases exceeded the 50% median reduction target in both modes. With zero routines the CLI improved by only 20%. Three additional 90-day runs per build, without warm-up, gave pipe medians of 18.84 → 1.30 ms, 514.45 → 6.26 ms and 6,252.58 → 22.31 ms at 0, 20 and 100 routines. The 100-routine CLI median went from 6,175.86 to 40.84 ms. Treat the 90-day results as exploratory. No tail claim follows from three samples.

The calendar now computes projected occurrences in one SQL query instead of writing a simulation for each day. In a separate trace of the 100-routine, 30-day request, SQL statements fell from 66,429 to 12, full-scan steps from 94,760 to 3,720 and SQLite VM steps from 5,871,008 to 189,017. Full-scan steps count only part of the rows visited. The old engine had only trace counters added for this check. Total owner CPU over the 24 timed requests fell from 32,094 to 281 ms. A separate five-call run sampled private resident memory every 2 ms plus sampling overhead. Observed engine peaks were 3.48 → 3.07 MiB at 100 routines and 2.27 → 2.27 MiB at 20. Short peaks can be missed. Full desktop RAM remains unmeasured on this build.

## Checks and remaining costs

- [Calendar checks](native/tests/calendar_checks.py) passed 39 comparisons against the candidate CLI, previous Blood and full Rust debug CLI, including 90-day capacity and agenda. Rust ordering is required. The older Blood agenda is sorted for comparison. Rust comparisons allow omission of a false `afterToday`, different explanation text and up to one minute of clock drift in `remainingToday`. Submitted Missed is checked separately. An additional 96 paired scheduling requests covered legacy, balanced, ASAP and deadline modes with varying split sizes, buffers, limits and deadlines.
- The five persistent tables matched before and after reads and rejected forecasts. Cases include stale templates, time off, pending work, duplicate slots, purged appointments, trash gaps, leap day, the 04:00 boundary and simulated spring and autumn wall-clock changes. Real timezone transitions and sleep/resume remain open.
- [Timer checks](native/tests/maintenance.py) used 100 routines and 500 finished timer records. Across 40 maintenance calls per condition the median fell from 5.12 to 0.81 ms with no running timer, 5.07 to 0.81 ms with one and 5.01 to 0.86 ms with two. The separate 200-call pulse medians stayed below 0.17 ms in this run. No quiet tick wrote records. Both countdowns paused cleanly.
- A repeat of 160 pipe calls showed mixed task-list p95 changes at 0, 20 and 100 routines (1.71 → 1.91, 1.96 → 1.73, 2.03 → 2.08 ms). One-day p95 with no routines rose from 0.68 to 0.72 ms. CLI tails varied, including an increase from 23.14 to 35.61 ms for the zero-routine view. Recheck under controlled load before drawing conclusions about small requests.
- [Scale checks](native/tests/measure.py) on 100, 1,000 and 10,000 tasks without active templates measured 200 edit p95s of 0.87 → 0.92, 0.84 → 0.88 and 0.86 → 0.82 ms. At 10,000 tasks, ten-sample medians were 23.72 → 24.88 ms for full load, 31.18 → 23.03 for Unfinished and 34.09 → 24.05 for scheduling ten tasks. One candidate load took 107 ms. Profile that path separately.
- Blood check, two transaction tests, lint and build completed. Lint retained advisory notes about adjacent string parameters. Nine Node tests and 37 Rust tests passed, with two ignored. Svelte reported zero diagnostics. Engine, workflow, Rust → Blood → Rust snapshot equality, backup/restore, simulated vault and staged and extracted GUI tests passed. The GUI appearance fixture disables reminders to avoid a revision race during 84 appearance changes. Production reminder behavior is unchanged.
- The local unsigned `artifacts/candidate/QuestHUD-Blood-win-x64.zip` contains nine verified files, 667,010 bytes compressed, SHA-256 `D68C044F2596EAC7E6C7898FEE80881DF697A491718B411B23DBE62B9C101C7D`. The older preview files were left in place. This candidate has no full-preview endurance, live sync, signed install or migration result.

# Blood Native preview · 31 December 2026

The owner selected Blood Native for the isolated Windows build. The Svelte application runs with a Blood engine and a Win32/WebView2 DLL. The [Android port](ANDROID.md) is planned. The unsigned Windows prerelease is for manual evaluation. The Android build, production profile migration and merge remain pending.

## Native widget follow-up

The Windows preview initially composited the translucent widget over an opaque WebView background. The host now enables DWM transparency, sets the WebView2 widget background alpha to zero and reserves no non-client frame. Edge pointer drags delegate resizing to Windows. Opacity remains a Svelte preference and applies once.

The Windows smoke check now requires a transparent WebView2 controller and equal widget client and window dimensions. Both the staged build and extracted archive passed. On the desktop at 150% display scale, the client and outer rectangles both measured 568 × 734 pixels. Changing a controlled backing patch between black and white produced a median change of 128 in each RGB channel, equivalent to 49.8% opacity at a 50% setting. Physical dragging, resizing, click-through and sign-in startup still need hands-on verification.

The local paired comparison and raw timings are in the ignored artifacts folder. It measures whole-process-tree RAM and CPU and end-to-end read-only CLI latency. The desktop applications used different display scales. Calendar projections warrant separate profiling before considering a cutover.

## Evidence for the preview

* The [build](native/build.ps1) completed Blood check, both native transaction tests, lint and compilation. Lint emitted advisory notes about adjacent string parameters. Svelte checks had zero errors or warnings. Nine Node tests and 37 reference Rust tests passed. Two live Rust release tests were ignored.
* [Engine checks](native/tests/engine.py) cover submitted Missed, draft isolation, manual Skipped, historical allocations, split moves, stale revisions, rollback, existing slots, timer switching, time off, offline preview/apply and writer exclusion. [Workflow checks](native/tests/workflows.py) exercised four recurrence policies, corrections, countdown expiry, Pomodoro, a process kill with an active timer and startup recovery. The Rust reference read the same complete synthetic snapshot after the Blood edits, including its revision. Unknown schema 2 was rejected.
* [Archive checks](native/tests/records.py) covered bilingual v4 conversion, source bytes, missing references, duplicates, merge conflict resolution, JSON history, SQLite backup and clean restore. [Sync checks](native/tests/sync.py) used libsodium with two marked profiles and a simulated endpoint. Independent field edits converged. Wrong key, concurrent writes, rollback and network failure preserved local state. No real Supabase endpoint, Windows credential write or real profile was tested.
* [Windows checks](native/tests/gui.py) passed on the build folder and the extracted ZIP. The in-process smoke test selected the first layout, initialized all three WebViews, checked all 84 layout/palette/mode states in the DOM, visited the navigation pages, queried monitors and toggled a simulated startup flag. The ZIP run took 2.482 s including test actions and shutdown. This is not a launch measurement. Physical click-through, notifications, DPI changes, sign-in startup and visual layout quality still need a hands-on Windows trial.
* The archive contained nine expected files. The packager compared every decompressed SHA-256 with its source. The updater self-test rejected an invalid signature and expanded the nine-file bundle in a scratch directory. Successful signed download, installation and rollback on a separate PC remain unverified. No existing signing key or release channel was used for these tests.

## Full preview latency

The [measurement script](native/tests/measure.py) used a persistent executable with UTF-8 pipes, a separate synthetic database per size, 50 reviewed tasks and no background cloud traffic. Times are milliseconds from request serialization to parsed reply, excluding rendering. Raw samples are saved locally in artifacts/preview-timings.json. Writes changed one title 200 times, detail had 100 samples and each heavier query had 10. The small query samples support medians only. Percentiles use nearest rank. These are one-machine observations.

| Tasks | Write p50 | Write p95 | Write p99 | Detail p50 | Load p50 | Unfinished p50 | Schedule 10 p50 |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 0.715 | 1.003 | 1.072 | 0.127 | 0.353 | 4.854 | 6.842 |
| 1,000 | 0.702 | 0.939 | 1.125 | 0.129 | 2.571 | 7.845 | 9.969 |
| 10,000 | 0.716 | 0.985 | 1.170 | 0.139 | 28.075 | 37.544 | 38.625 |

The original lab's eight-hour endurance run passed the sampling continuity check (`python lab/verify.py --soak`). It recorded 481 samples over 28,800 seconds with a maximum gap of 60.3 s. Private memory in MiB at start, end and peak was 3.641/4.914/4.980 for Rust, 7.445/7.988/7.988 for the Tauri host and 4.094/4.598/4.664 for Native. These are the earlier engines only. No eight-hour claim applies to the full preview.

# Blood lab · 30 December 2026

The [local comparison](lab/report/index.html) and [method](lab/README.md) cover a common two-window Svelte fixture with Rust 0.4.3 modules, Tauri with a Blood sidecar, and Blood with a Win32/WebView2 DLL. Production behavior outside the [coverage matrix](lab/coverage.md) remains unverified. These are isolated samples. No production updater, keys or task data were used.

- Reference checkout checks passed 9 Node tests, the Svelte build with no diagnostics, and 37 offline Rust tests. Two live release tests were ignored. The Blood native suite passed two transaction tests, check and build. Lint advised grouping the adjacent string parameters in the positional SQLite adapter.
- Windows SQLite returned NULL for the localtime modifier. Blood uses a Windows wall-clock binding for the local tracking date. The initial Tauri sidecar launcher failed to propagate a rejected schema. A startup handshake corrected that failure. All 15 final checks passed, including SQLite round trips, concurrent CLI reads, stale requests, lock contention, injected failure and recovery.
- All 18 final UI runs reached the expected revision in both windows, with 0 failed exits and 0 tracked child PIDs remaining after the grace period. These are in-process UI timings. Physical click-through, mixed DPI, dragging and full product controls have not been independently verified.
- 24 synthetic scale scenarios ran 24,000 edits, 2,400 detail reads and 72 measured full loads. All passed SQLite integrity and revision checks. Sample size for startup is three per condition per host. Detail lookup uses different access patterns. Results compare implementations, not languages in isolation.
- The engine-only eight-hour trial completed. Its local evidence is in artifacts/soak.json. See the sampling and memory summary above.

# Pilot validation · 15 December 2026

## Observed

- Original checkout 2c1f87e. The existing frontend uses HTML, CSS and JavaScript with Python and Qt WebEngine. The old tests passed in isolation, including 58 Node and 48 Python checks. Software-rendering checks did not reproduce a physical whole-window flash. The rewrite changes the renderer and update path together, so no single cause is established.
- The private v4 rehearsal checked two conversions, duplicate import, backup reopen, original bytes, entity counts, session milliseconds and review notes. Source and rehearsal SHA-256 matched after testing. Missing historical routine references were preserved without synthesizing schedules.
- Ten Rust tests passed with the copy supplied. Coverage includes malformed input, stale and duplicate commands, a simulated event insert failure, timer switching, recovery, Pomodoro, recurrence, the 04:00 year boundary, explicit occurrences, vault authentication and edit merging. Two Node report tests passed for clipped intervals, overlap, manual time and countdown limits. Svelte diagnostics reported zero errors and warnings.
- The Windows debug executable using packaged frontend assets passed a synthetic two-window test. It captured and scheduled a task, paused timing, edited a mixed Persian/English title, toggled completion 32 times and compared four unchanged sidebar samples. The last run measured 26 ms p95 click to DOM update. It exercised seven layouts × six palettes × two modes by checking state and dialog visibility. It also checked a backup, completion from the widget, and persistence of a review draft and Daybook with Carbon colors across restart.
- WebView2 logged a window-class unregister warning with error 1412 on test shutdown. Relaunch completed successfully. Track recurrence on packaged builds.

## Outstanding release gates

1. Test the unsigned installer on a clean offline Windows VM. Verify install, upgrade, rollback, real notifications, login behavior and profile recovery. Run a full restore through the file picker. Record build hashes and cutoff revision.
2. Check actual display flicker with the native frame visible, scaling and mixed monitors. Measure cold start, idle CPU, memory, cross-window latency and long histories. DOM timing and sampled pixels cannot prove physical frame stability.
3. Compare imported reports and recurrence with actual working days. Check sleep and resume, alert delivery, days off added after generation and rescheduling of multi-day allocations. The pilot has no automatic reverse migration or post-cutoff replay.
4. Verify the encrypted adapter on two offline PCs with test identities and a qualifying zero-cost project. Include interrupted uploads, revoked sessions, wrong keys, quota exhaustion, independent edits and recovery. No provider was provisioned. No real data was uploaded.
5. Keep the legacy startup unchanged until visible trial acceptance and recovery sign-off.

## Windows startup and timer alerts

- Verified detection against the existing Windows startup shortcut in read-only mode. The isolated desktop test enabled startup, reopened Settings, checked for exactly one link and disabled it. Windows login has not been tested.
- The timer regression covers commit retries, rejected commands, silent automatic pauses, manual finishes, completion, expiry, Pomodoro transitions and muted notifications. Native tests suppress external alerts. Verify banner visibility and audible Default and Reminder sounds on the target Windows account.
- A restart test exposed an early load before database registration. Windows now open after state registration and timer recovery. The repeat run passed including both windows, all 84 appearance states and relaunch.

## Review catch-up and historical corrections

- Compared the ordered pending dates with the legacy planner using a read-only profile. The two sets and ordering matched. The reference test accepts QUESTHUD_REVIEW_REFERENCE_DB and QUESTHUD_EXPECTED_DATES as an ordered JSON array.
- Rust tests cover a new database, missing and draft dates, days off, skip, a 01:00 prompt with a 04:00 boundary, snooze expiry, atomic outcome validation, independent allocations and time correction history.
- The synthetic Windows test selected a missing day, entered a note, skipped, reopened and submitted the review. The suite also checked the startup switch, backup, widget and restart. Actual scheduled notification delivery remains a manual check.

## Audit follow-up smoke checks

The Rust suite reported 20 passes, including overlapping exclusions, restoration, category identity and conflict selection on synthetic v4 merge. Optional external fixtures were not supplied for this run. Three Node tests passed including the workload projection case. Svelte checks and the production frontend build passed. The rollback script was exercised in CheckOnly mode. No live rollback, desktop interaction suite, physical multi-monitor, alert audio or two-device sync test was performed for this follow-up.
## Daily routine rollover

The recurrence tests cover a long offline gap, 04:00 rollover, repeated ticks, independent obligations and time-off restoration. The active-list test distinguishes dated habits, undated legacy copies and independent work. Check that the calendar keeps dated entries and that a paused timer remains accessible across rollover.

## Unfinished Tasks branch

The branch passed five Node tests, the production UI build with zero Svelte diagnostics, and 32 Rust tests. The published release check is deliberately ignored before distribution. The new tests cover selective moves, rejection without partial writes, stale versions, repeated operations, historical filters, rest days, missing capacity, time fallback, offline lock and backup creation.

On Windows the debug build with custom-protocol passed both native.mjs suites. Use node tests/native.mjs --unfinished for a disposable two-window check of review filtering, smart preview, cancellation, manual scheduling, saved minutes and restart. The general suite covered 84 layout, palette and mode combinations. The skill was also exercised on a disposable SQLite profile. Physical multi-monitor/DPI checks, multi-device cloud conflict tests and signed public upgrade testing remain separate release checks.

## Signed releases
The v0.3.0 public download passed check_public_release. The Windows publisher reproduced its signature and completed a scheduled no-op poll. Confirm the next real bump produces a candidate and signed public assets. A live upgrade with restart and profile rollback remains a separate disposable-profile check.
The isolated publisher test uses an ephemeral identity and simulated GitHub responses to verify the complete candidate-to-download path, duplicate suppression and rejection of a fork. It never uses the production key.

## 0.4.0
GitHub-hosted isolated signing replaces the historical local publisher. The scheduler uses existing allocation rows with no schema change. Unit tests cover due-date ordering, buffer and rest limits, splits, repeat warnings, rollback and historical retention. Run both native suites on disposable profiles and check the public signature after publishing. A live-profile upgrade is deliberately separate.

The hosted Windows runner refused WebView2 test connections even with the runtime present. CI uses the isolated Svelte and Rust scheduling test instead. Run npx playwright install chromium --only-shell followed by node tests/smart-ui.mjs after building debug. Full widget and restart verification requires an interactive desktop.

### Release verification, 25 December 2026

[Run 51701591615](https://github.com/AmirXeno/QuestHUD/actions/runs/51701591615) built v0.4.0 from 65f16d5, signed it in the main-only environment, published both assets and compared both downloads. The native public-release test verified the downloaded signature. The hosted Svelte and Rust integration test passed. Both local desktop suites passed on disposable profiles after narrowing the test selector to the status message. The main window and widget agreed after transfer and restart. Both v0.3.0 and v0.4.0 read the same two-part transfer on an isolated database copy with integrity checks passing. No in-place update or live data restore was performed.

### Widget controls, v0.4.1

All 7 Node tests and 35 offline Rust tests passed. Svelte checks, the production frontend build, Smart Schedule UI, and both Windows desktop suites passed on disposable profiles. Tests covered native collapse and restoration, timer panel controls, grip hit testing, Kanban dragging, static and editable context menus, backup creation, transfers, restart and draft retention. The desktop suite sampled 32 task changes at 33 ms p95 and checked 84 appearance combinations. Chromium with simulated commands also covered parallel timers. Manual movement across monitors with different DPI remains unverified.

## 0.4.2 repository bridge

Local Windows checks passed for the 0.4.1 to 0.4.2 version step, seven frontend tests, frontend build, 36 Rust tests and Smart UI with a synthetic profile. The live bridge test verified the signed public 0.4.1 Windows asset using repository ID 1277500860. The installed profile was not opened by the tests. Confirm the signed 0.4.2 release, installation, backup and restart before the repository rename. The new name has only been exercised with fixtures.

Release v0.4.2 passed [checks, signing and publication](https://github.com/AmirXeno/QuestHUD/actions/runs/52207838021). The 0.4.1 updater rehearsal fetched and verified 0.4.2, backed up a synthetic SQLite task, replaced a disposable executable and verified the rollback bytes and both task snapshots. The 0.4.2 client verified its published assets against the embedded key. This rehearsal did not run a real profile or restart the installed client.

### Repository rename

After the move to AmirXeno/QuestHUD, repository ID 1277500860 still resolved to v0.4.2. The Windows test suite passed 36 tests. Both opt-in release checks downloaded and verified the signed public assets under the new name. The client reported published=true and next=None on 0.4.2. The production-release environment and the checks workflow remained active. A future version bump will exercise signing under the new name.

## 0.4.3 daily order and tray controls

- Run `npm run build` then `node tests/day-order-ui.mjs` with Playwright Chromium. Set QUESTHUD_TEST_CHROMIUM for a local executable. The built UI passed main and widget moves, Calendar changes across two days, reload and independent Board order with a simulated Tauri bridge.
- Node tests cover hidden positions, stale IDs, manual overrides and new tasks. Rust tests cover both tray transitions, explicit enable and unlock, and checkbox recovery after a failed window change.
- The active desktop instance was left running. Native WebView2 suites and real tray hit testing remain unverified. On a disposable Windows profile, show the widget over another window, check Widget click-through, confirm clicks reach the window below, uncheck and verify widget input. Repeat using the in-app control and confirm Show / unlock and reset clear the check mark.
