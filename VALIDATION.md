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

The original lab's eight-hour endurance run was still running at 21,139 seconds with 353 samples and a maximum observed gap of 60.3 s. It measures the earlier engines only. Use `python lab/verify.py --soak` for its final state. No eight-hour claim applies to this preview.

# Blood lab · 30 December 2026

The [local comparison](lab/report/index.html) and [method](lab/README.md) cover a common two-window Svelte fixture with Rust 0.4.3 modules, Tauri with a Blood sidecar, and Blood with a Win32/WebView2 DLL. Production behavior outside the [coverage matrix](lab/coverage.md) remains unverified. These are isolated samples. No production updater, keys or task data were used.

- Reference checkout checks passed 9 Node tests, the Svelte build with no diagnostics, and 37 offline Rust tests. Two live release tests were ignored. The Blood native suite passed two transaction tests, check and build. Lint advised grouping the adjacent string parameters in the positional SQLite adapter.
- Windows SQLite returned NULL for the localtime modifier. Blood uses a Windows wall-clock binding for the local tracking date. The initial Tauri sidecar launcher failed to propagate a rejected schema. A startup handshake corrected that failure. All 15 final checks passed, including SQLite round trips, concurrent CLI reads, stale requests, lock contention, injected failure and recovery.
- All 18 final UI runs reached the expected revision in both windows, with 0 failed exits and 0 tracked child PIDs remaining after the grace period. These are in-process UI timings. Physical click-through, mixed DPI, dragging and full product controls have not been independently verified.
- 24 synthetic scale scenarios ran 24,000 edits, 2,400 detail reads and 72 measured full loads. All passed SQLite integrity and revision checks. Sample size for startup is three per condition per host. Detail lookup uses different access patterns. Results compare implementations, not languages in isolation.
- The engine-only eight-hour trial publishes separate live evidence. Confirm status, elapsed time and continuity in artifacts/soak.json before reporting an endurance pass. Those measurements predate the Native decision.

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
