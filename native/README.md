# QuestHUD Blood Preview for Windows x64

Extract the entire package into its own writable folder. Launch **QuestHUD-Blood.exe**. The app needs a current Windows 11 x64 system with WebView2 Runtime and Windows SQLite supporting ordered JSON aggregates. Keep the UI folder, both DLLs, license files and updater beside the executable. This is an unsigned experimental build for personal evaluation.

## Try it safely

The main window starts at the layout chooser. Use the notification area icon to show the main window, unlock the widget or quit. Closing a window hides it. Quit pauses running timers. This profile lives in `%LOCALAPPDATA%\local.questhud.blood.preview`. The stable app, its credentials and its database are separate. The preview begins empty. No automatic data migration occurs.

For an evaluation with existing data, use a copy of a verified SQLite backup made through the stable app. In preview Settings choose Restore on a clean profile. Keep the original backup. For v4 JSON, use Import on a fresh profile or Merge for exports with stable IDs. Review alternatives before resolving conflicts. JSON history exports are for inspection. Use SQLite snapshots for recovery.

After Submit, a regular task marked **Missed** appears in Unfinished. Smart Schedule starts tomorrow for today's Missed tasks. Open timers and existing future bookings block automatic moves. **Skipped** keeps the item available for manual planning. Drafts do not apply a new outcome. Routines follow recurrence rules. The on-disk outcome remains `notDone`.

## Network and recovery

Leave sync disconnected during evaluation with real data. A manual connection uploads encrypted records and can change a shared vault. Use a separate test account. Windows credentials and Start with Windows use identities specific to the preview. Updates check the latest QuestHUD GitHub release only on demand. They require a separately signed Blood archive and local permission to run PowerShell. The stable EXE cannot update this build.

If startup fails, check WebView2, the DLLs, the Windows SQLite version and the profile's error.txt. If another writer owns the preview, use its tray menu. To recover, quit the preview, preserve the entire preview profile under a new name and relaunch into an empty profile. Restore the last verified snapshot. Disable preview startup and disconnect test sync before shelving it. Retain the old package or the updater's previous-* folder for binary rollback. Never overwrite the installed QuestHUD folder.

Source builds, test commands, known gaps and the Android roadmap are in the experimental branch's README.md, VALIDATION.md and ANDROID.md.
