# Android port · planned next

Blood Native is the selected Windows path. An Android port is planned soon, after the Windows preview is reviewed. This branch does not ship an APK. The Windows lab measured Windows shells. The owner accepts the p99 trade-off for personal use. Keep tracking it during regression testing. The Windows results cannot predict Android performance.

## Shared contract

Keep the Svelte screens, command and event payloads, protocol 1, SQLite schema v1, v4 import, tracking-day boundary, revision checks and backup fixtures portable. Keep the stored review outcome `notDone`. Only submitted Missed outcomes change Smart Schedule eligibility. Routines keep their recurrence. Run the same synthetic corpus on both platforms.

The Blood domain uses Host services. Prototype an arm64 Android build with the NDK, including unwind, FFI and runtime dependencies, before promising binary reuse. Verify SQLite JSON functions, aggregate ordering, date arithmetic and backup support on the oldest target. Bundle a compatible SQLite if necessary. Test local time changes, daylight saving and process death mid-session.

## Android adapters

* Replace Win32 and WebView2 with an Android activity and a restricted local WebView bridge. Serve only packaged assets, allow messages only from the app origin and block external navigation.
* Use app-private storage, Android Keystore for device secrets, the system document picker for copies, and the same versioned authenticated vault format. Never copy Windows credentials. Require explicit pairing and a tested recovery path.
* Use Android notifications and OS scheduling for reminders. Decide on foreground service behavior for running timers after testing process death and battery restrictions. Never depend on a permanent background WebView.
* Replace tray and click-through interactions with a home screen widget, shortcuts and notification actions. Make Review, Unfinished and split preview usable on a narrow touch screen, with Persian text and the soft keyboard.
* Keep Windows update assets and signing separate. Decide the Android distribution and signing model before the first internal build.

## Acceptance before rollout

Test a fresh install and round trip of synthetic desktop backups, offline changes on two devices, conflicts and recovery from interrupted sync. Check notification permission denial, background restrictions and reboot. Record cold and warm startup, memory, battery drain and action p50/p95/p99 on a physical midrange arm64 phone. Do not pair the production vault or migrate the primary profile during this work.
