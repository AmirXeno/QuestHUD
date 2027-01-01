# QuestHUD Next for Windows

[Windows benchmarks](BENCHMARKS.md) · [Latest signed release](https://github.com/AmirXeno/QuestHUD/releases/latest)

**Windows releases since 0.4.4 include separate signed updates for Rust and Blood.** Use Settings → Check for updates in your current app. For a first Blood installation extract the entire QuestHUD-Blood-win-x64.zip into its own writable folder. Each app retains its own profile. Switching apps does not transfer or synchronize data. The [development handoff](BLOOD-HANDOFF.md) covers the read-only calendar rewrite, measured UI latency and remaining checks. The stable app remains on Rust/Tauri.

**QuestHUD Blood** uses the Svelte application, a Blood domain and SQLite owner, a Win32/WebView2 host and Windows C bindings. Rust 0.4.3 at 5022ad5 remains the reference. The Native package builds without Cargo or Tauri. The user accepted the p99 trade-off for personal use. The [original comparison](lab/report/index.html) measured a smaller fixture. See [current evidence](VALIDATION.md), [Blood and recovery guide](native/README.md) and [planned Android port](ANDROID.md).

## Build and evaluate Blood Native

Use Windows 11 x64, Windows SDK, MSVC linker and libraries, LLVM under Program Files, Blood 0.0.29, Node with npm, PowerShell 7, Python 3 and the WebView2 Runtime. Windows SQLite must support ordered JSON aggregates. The build uses winsqlite3 and verifies the WebView2 SDK and libsodium NuGet packages. Start PowerShell at the repository root.

The [toolchain installer](native/toolchain.ps1) verifies the SHA-256 of the [Windows x64 release](https://github.com/anomalyco/blood/releases/tag/v0.0.29), keeps Blood under `artifacts/sdk` and installs its bundled skill in `.agents/skills/blood`. For offline setup pass `-Archive "$HOME\Downloads\blood-0.0.29-windows-x86_64.zip"`. Preserve any local skill edits before replacing a different copy. The build selects the project compiler. A fresh shell outside the build still uses the system PATH.

```powershell
$env:QH_CANDIDATE = '0'
./native/toolchain.ps1
npm ci
./native/build.ps1
python -X utf8 native/tests/engine.py
python -X utf8 native/tests/workflows.py
python -X utf8 native/tests/records.py
python -X utf8 native/tests/sync.py
python -X utf8 native/tests/gui.py
python -X utf8 native/tests/calendar_checks.py
python -X utf8 native/tests/maintenance.py
python -X utf8 native/tests/navigation.py
python -X utf8 native/tests/measure.py
./native/package.ps1
python -X utf8 native/tests/gui.py --package
```

Run **artifacts/next/QuestHUD-Blood.exe** in place, or extract **artifacts/QuestHUD-Blood-win-x64.zip** into a new folder. This build includes the native dark/light title bar. Quit any previous Blood preview from its tray before launching. Both preview builds use the same preview profile, separate from stable. Setting `QH_CANDIDATE=1` selects an alternate stage under `artifacts/candidate` for the build, tests and packager. Quit an active build before replacing its files.

Never point tests at an installed profile. The workflow test checks both SQLite directions when the phase 0-3 `artifacts/reference.exe` from [the lab](lab/README.md) exists. The GUI tests use hidden app windows and disposable profiles. The performance test writes raw observations to `artifacts/preview-timings.json`.

### Compare forecasts and navigation

Run the following after the build above. The optional Rust comparison requires the full debug CLI. For paired runs supply the unmodified preview EXE built from `9ba1a2d` with the same Blood compiler, saved here as `artifacts/benchmark-029.exe`. Omit `--previous` or `--baseline` and its path to measure only the candidate. The timing harness uses psutil (tested with 7.2.2) in Python or in `artifacts/python`.

```powershell
cargo build --locked --manifest-path src-tauri/Cargo.toml --bin questhud-next --features custom-protocol
python -X utf8 native/tests/calendar_checks.py --rust --previous artifacts/benchmark-029.exe
python -X utf8 native/tests/navigation.py --baseline artifacts/benchmark-029.exe --routines 100
python -X utf8 native/tests/forecast.py --baseline artifacts/benchmark-029.exe --samples 24 --days 1 7 8 30 --output artifacts/paired.json
python -X utf8 native/tests/forecast.py --baseline artifacts/benchmark-029.exe --days 90 --only capacity90 --warmup 0 --samples 3 --output artifacts/paired-90.json
python -X utf8 native/tests/forecast.py --baseline artifacts/benchmark-029.exe --mode pipe --days 30 --only capacity30 --sample-uss --warmup 1 --samples 5 --output artifacts/paired-memory.json
```

Run memory sampling separately to avoid distorting latency. With a marked test profile, setting `QH_LAB_SQL=1` also writes per-request statement, full-scan step and VM step counts to stderr. See [validation](VALIDATION.md) for the measured distributions and limitations.

For the current Rust 0.4.3 comparison, build the optimized reference CLI in a separate target directory. The harness redirects both release and debug profile paths into marked synthetic folders. The final command expects the earlier preview from the candidate stage.

```powershell
cargo build --locked --release --manifest-path src-tauri/Cargo.toml --features custom-protocol --bin questhud-next --target-dir artifacts/main-target
python -X utf8 native/tests/compare_main.py --main artifacts/main-target/release/questhud-next.exe
python -X utf8 native/tests/navigation.py --routines 20 --sessions 10000
python -X utf8 native/tests/large_reads.py --previous artifacts/candidate/next/QuestHUD-Blood.exe
```

The UI bridge in native/bridge.ts adapts existing Svelte calls. The SQL statements and validation live under native/engine. Native Windows host code is under native/windows. The CLI accepts one JSON object on stdin with --questhud-json and exits. Use an explicit action, revision and skill operation ID for preview/apply. Only the desktop owner and offline apply may write. The isolated CLI opens the preview database only.

## Reference application

The following instructions describe the retained Rust/Tauri reference. Its release and profile commands are outside the Blood experiment.

A local Windows task manager with a main window, independently filtered floating widget and tray. No account is needed. Next is the primary application. It keeps its own profile separate from legacy Python/Qt data. Start with Windows is optional and detects existing shortcuts.

[Set up the optional sync server](sync/SETUP.md) · [Database schema](sync/supabase.sql) · [Access checks](sync/verify.sql)

## Daily task order

Use ↑ and ↓ in Today, the widget’s Today view or Calendar → Day plan. Each tracking date has its own order. Filtered moves swap visible neighbors and leave hidden rows in place. In Board and Orbit layouts, arrows in Today work within a column or project. Use a list layout or the widget to move across groups. The Board page keeps its own ranking.

Tasks initially follow Board order. Titles equal to `شروع روز` or `پایان روز`, or starting with either label followed by `•`, default to the beginning or end. Manual moves take precedence for that date. New work appears before trailing closing tasks. Reordering does not change bookings, reminders or completion.

## Widget controls

Right-click the QuestHUD icon in the Windows notification area and toggle **Widget click-through**. A check mark means mouse clicks pass to the window underneath. Uncheck it to interact again. Show / unlock, reset and moving the widget to a display also restore mouse input. The widget starts interactive on each launch.

Drag the grip or QuestHUD title to move the widget. **−** folds the window to its title bar. **＋** restores its previous dimensions. The timer button counts running timers and opens a scrollable panel from either view. Press it again to return. Paused sessions stay available to resume. **Stop** ends the session and leaves the task open. Use the tray's reset command if the widget is hard to reach.

Both windows keep text selection and the native editing menu in text fields, including search and task entry. Static labels no longer select text or open the browser menu.

## Unfinished Tasks

Open **Unfinished Tasks** beside Today. Filter by title, project, date and one or more review outcomes. A match can come from an older review. Each open task appears once with its latest outcome, next date and estimated remaining time. Expand History & checklist to see why it matched. Overdue tasks also appear when they have no scheduled date. The date range applies to the matching review, overdue deadline or next booking. Routine occurrences are hidden by default and cannot be moved in bulk.

**Move dates** lets you select individual appointments. Check the original dates and minutes before applying. Unselected dates and deadlines stay in place. If two entries would land on the same task and day, choose a different date. An occupied destination is never silently overwritten.

**Smart Schedule v2** previews the selected work over 1–90 tracking days (7 including today by default). Balanced favors lighter days by projected utilization. ASAP uses the earliest fitting day in priority order. Deadline-driven handles earliest deadlines first. All modes prefer on-time placement and flag unavoidable lateness. They skip active timers, existing current or future bookings, routines and tasks last marked Skipped or Done.

- Enter total minutes per day or use Fill & recalculate for all blank days in the preview. No limit means no scheduling on that day. Defaults reserve 20%, protect Friday and reduce Sunday, Tuesday and Thursday by 25% before the buffer. Existing bookings and projected routines consume the budget. Today is capped by the minutes left until your tracking day ends.
- A major task has at least 60 minutes remaining. Each part uses one of three default major slots that day. Existing allocations of at least 60 minutes count toward the cap. Change the 30-minute estimate fallback before opening the preview. The warning counts distinct recorded rescheduling days (default 3).
- A whole task is preferred if it fits before the deadline. Otherwise the planner can split across dates with a 30-minute minimum per part. Parts must stay together and sum to the estimate. Unplaceable work stays untouched. Explanations describe the original proposal. Recalculate after changing preferences and use Apply to commit. Preferences stay on this device. Temporary date limits last for the current page only.


Every bulk transfer first creates a local SQLite backup. A changed revision or day invalidates the preview. Cancel and reopen it to use fresh data. The operation commits through the same event log as the desktop and widget. No schema migration is required.

## Local Codex skill

Copy [skills/questhud](skills/questhud) to the Codex skills directory and start a fresh session. See the [skill installation guide](skills/questhud/README.md) for supported operations. The optional JSON client uses a local process with no network listener. Reads work alongside the app. Quit the desktop before applying offline edits.

## Updates

Use **Settings → This computer → Check for updates** to check stable [GitHub releases](https://github.com/AmirXeno/QuestHUD/releases). Version 0.4.2 and later use the repository ID for release discovery. If an older client cannot check for updates, follow the [manual recovery steps](RECOVERY.md#clients-older-than-042). Checking is manual and optional. Save drafts and pause timers before choosing Install and restart. Windows x64 builds verify the signature, back up SQLite and keep the previous executable. Use a writable folder. Builds before 0.2.0 need one manual upgrade. See [releasing](RELEASING.md) and [recovery](RECOVERY.md).

## Try it safely

1. On Windows x64 with WebView2, run artifacts/QuestHUD-Next.exe. The alternative setup executable includes the offline WebView2 installer. The local builds are unsigned. Compare Get-FileHash with artifacts/SHA256SUMS.txt before moving builds between computers.
2. Choose Fusion, Carbon, Daybook, Orbit, Planner, Board or Focus. Open Customize workspace to mix each layout with a palette and light or dark mode. Try Daybook with Carbon colors. Use Settings to create additional workspaces. The last selected workspace and its layout reopen automatically.
3. For an empty test, enter a title in Inbox and press Enter. To try your own history, import a **copy** before creating any tasks. See [recovery](RECOVERY.md). The installed and direct executables use the same local profile.
4. Schedule a card for Today, change its deadline independently, and place it on one primary board. The last column means complete. Reopen before moving completed cards. Custom boards have editable columns. The built-in board uses fixed columns.
5. Show the widget from the sidebar or tray. Choose its view and filter separately. Closing windows hides them. The tray process owns timers and reminders while signed in. Use Show / unlock widget to reverse click-through. Pause timers and quit ends the process and records window placement. There is no separate Windows service.
6. Starting a task pauses other running timers by default. Choose parallel timing explicitly for overlapping work. Breaks do not count toward effort. A recovered running interval needs attention. Check it before adding any unrecorded time manually.
7. First work captures the daily plan. Review the Inbox when useful, record outcomes, leave a note for tomorrow and reschedule carryover manually. Daily capacity uses weekday hours. The default day starts at 04:00. Board reminders follow wall-clock time.

## Delete and restore tasks and planning items

Open a saved task with ••• and choose Delete task → Move to Trash. The Delete key opens the same confirmation for a selected card when shortcuts are enabled. Cancel keeps your draft. Deletion discards unsaved edits, stops the task timer and keeps recorded time. Deleting a routine occurrence leaves its template and later dates intact.

In Planning, choose Delete next to a goal, period or project, including inside the archived section. Confirm Move to Trash. Linked items remain available. Restoring reconnects unchanged links. A filter for a deleted project falls back to all projects.

In Routines, use Delete → Move to Trash to stop a schedule. Its existing cards, calendar entries, reviews and logged time remain available. Restore within 30 days to return to the previous active, paused or archived state. An active schedule resumes on its next eligible date after restoration. Days spent in Trash are skipped. To remove an existing card too, delete that card separately.

Open Archive → Trash → Restore within 30 days of deletion. Restored tasks keep saved allocations and completion state. Timers stay stopped. If the original column was removed, the card returns to the first column. Regular archived items do not expire.

Cleanup runs at startup and on the next maintenance tick after 30 days. Existing Trash entries use their last update time. Expiry replaces the item with a deletion marker to prevent accidental recreation and keep time references valid. The app cannot restore an expired item from Trash. This is not a secure erase of backups, event history, logged time or previous exports.

## Catch up on reviews

Open Review and choose a pending date, or use Show all for the full list. Today and the widget also link to pending reviews. The queue includes dates with no task activity from your tracking start onward. Days off are excluded. Snooze delays prompts while keeping the queue visible.

Record an outcome for each open scheduled task or routine. Done completes that task on the selected tracking day. Skip day retains notes and leaves tasks unchanged. Reopen review restores draft status and preserves completed work. The Inbox remains optional. Review covers all projects regardless of workspace filters.

Calendar and Review show time entries. Editing a finished timer converts its full duration to manual minutes and keeps its original intervals in history. Open Settings to check flagged imported time. In task details choose Add or update only this day to split effort across dates.

## Planning and history

Daily routines reset at the configured day boundary (04:00 by default). Only today's scheduled occurrence appears in active task lists. QuestHUD skips automatic catch-up for days spent offline. Calendar and Review keep dated history, including unfinished occurrences. Calendar can add a past occurrence explicitly. Archive shows at most one card per routine template, choosing the latest archived occurrence. Independent tasks with matching titles stay separate. Timers, sessions and completed history remain accessible. Choose separate obligations for recurring work that must accumulate across missed dates.

- In Planning, enter minutes in a weekly cell. Clear a regular allocation to remove it. Choose the week start and daily capacity under Settings → Timers, reminders & keys. Open Planning progress for linked totals.
- Calendar shows the month, daily counts and review status. Pick a date to add a routine or clear time off. Use Routines to clear a range across overlapping periods. Restored templates start paused.
- Move open board cards with the up and down arrows. Choose a countdown preset in task details. Save note only keeps timer intervals intact.
- Widget appearance controls zoom and placement. Ctrl+Shift+R resets the focused widget. The tray can recover a hidden or inaccessible widget. Completed and Sessions respect the widget filters.
- Board reminders have their own preview in Settings. A live reminder repeats every ten minutes until opened, dismissed or expired. Snooze hides it for ten minutes. Preview does not schedule another reminder.
- Analytics groups effort by category and shows routine outcomes and overruns for selected dates. The seven-day outlook starts tomorrow and combines allocations with estimated routine minutes. For schedules dependent on completion, only the next unblocked occurrence is projected.

See [the v4 feature audit](FEATURE-PARITY.md) for coverage and manual checks.

## Start with Windows

Open Settings → This computer → Start with Windows. This device-only switch reads the current user's Startup folder on entry and when the main window regains focus. An existing shortcut to this executable counts even if renamed. Enabling reuses it. Disabling removes shortcuts pointing to this executable. A conflicting QuestHUD Next installation or unrelated shortcut with the reserved name requires manual review in shell:startup.

Keep the executable in a stable location. If Windows has separately disabled the entry in Task Manager → Startup apps, enable it there. The switch reports shortcut presence. Verify sign-in after installation.

## Timer notifications

Settings → Timers, reminders & keys → Local notifications controls Windows alerts on this PC. Starts and resumes use the Windows Default sound. Countdown expiry, Pomodoro focus and break endings, manual finishes and completion with an active session use Reminder. Pauses are silent. Closing an already expired session does not repeat the alert.

The toast shows the task title, which may be visible on a locked screen. Check Windows Settings → System → Notifications, app sound permissions, volume and Do not disturb if banners or sounds are missing. The portable app registers its per-user notification display name on first timer alert. The app must remain running in the tray for expiry alerts.


## Keys

Ctrl+K opens commands. N captures. / focuses search. Up and Down select a visible task. E edits, X toggles completion and T schedules for today. Space controls timing outside buttons. Use normal Tab and Enter on buttons. Text inputs and composition are guarded. Settings allows changing capture and Today keys or disabling task shortcuts.

## Build and verification

Use x64 Windows, MSVC C++ build tools and Windows SDK, Rust stable MSVC, Node 26 with npm and WebView2. Run from this directory. Development uses the normal profile unless you specify a test directory. Keep a single instance open.

~~~powershell
npm ci
npm test
npm run build
cargo test --locked --manifest-path src-tauri/Cargo.toml
cargo build --locked --manifest-path src-tauri/Cargo.toml --features custom-protocol
node tests/native.mjs
npm run tauri build -- --bundles nsis
~~~

For hot reload set QUESTHUD_TEST_PROFILE to an empty dedicated absolute directory in the development shell, then run npm run tauri dev. The release executable ignores this override. The packaged installer is under src-tauri/target/release/bundle/nsis. Bundling can require internet access on the build machine.

Rust owns IPC, window lifecycle and reminders in src-tauri/src/main.rs, SQLite and revision history in store.rs, work rules in domain.rs, v4 conversion in migrate.rs and optional encrypted sync in cloud.rs. Svelte uses model.svelte.ts for commands and revision reconciliation. App.svelte hosts both windows. Editor.svelte, Insights.svelte and Sync.svelte handle forms, reports and pairing. See [developer guidance](CLAUDE.md), [sync preview](sync/README.md) and [validation](VALIDATION.md).

## Troubleshooting

If the main window disappears, click the tray icon. For missing windows after a monitor change, quit and move only the two geometry JSON files to a safe location before reopening. On a database or startup error keep the entire profile and check available space, permissions and WebView2. Never reset a profile to repair a failed upgrade. If a change conflicts, keep your draft, compare the latest record and retry. Review Settings for sync failures. If rendering flashes, record the action, scaling, monitor, theme and whether the widget was visible. Keep using the legacy build until the issue is resolved.

## Publishing
GitHub Actions tests, builds, signs and verifies version bumps on main. See [release operations](RELEASING.md#automatic-releases).
