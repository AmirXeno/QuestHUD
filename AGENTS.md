# QuestHUD development

## Experimental Blood branch

Start with [BLOOD-HANDOFF.md](BLOOD-HANDOFF.md). Windows preview development resumed on 1 January 2027. The Windows release includes independent Rust and Blood packages. Preserve both profiles and update channels. Use the project Blood 0.0.29 compiler and matching skill from [toolchain.ps1](native/toolchain.ps1). Run the calendar comparison and WebView2 navigation checks in [README.md](README.md) when changing forecasting or scheduling.

For phases 0–3 use [lab/README.md](lab/README.md) and [lab/coverage.md](lab/coverage.md). Rust remains the reference at 5022ad5. The owner selected Blood Native for phases 4–7. Run the build and verification commands in README.md. Keep Blood authoritative for the preview domain and revisions. Adapt only the platform services and window bridge for each host, in preparation for ANDROID.md. Test with marked artifacts/runs folders only. Never rebuild running lab workers or pair a live account during testing. Preserve SQLite schema v1, protocol 1, submitted notDone semantics and the stable install. Do not release, sign, merge or migrate the main profile without separate approval.

## Rust reference conventions

Read CLAUDE.md, README.md, RECOVERY.md and RELEASING.md for existing conventions. Keep the profile identifier and history compatible across upgrades. The Svelte components present state. Rust owns recurrence, time accounting, transfers and validation.

- Unfinished Tasks uses src/Unfinished.svelte, src-tauri/src/unfinished.rs and the shared read protocol in assistant.rs. Keep the UI and CLI on the same eligibility rules. Forecast through a discarded edit overlay. Never persist projected occurrences.
- Route grouped moves through Action::Transfer and the existing revision-checked transaction. Never loop over Plan for a partial selection. Preserve original deadlines, review outcomes, time entries, unrelated dates and timer ownership.
- The offline CLI and desktop use the same OS file lock. Keep the editing allowlist narrow. Do not copy private profiles, credentials, signing files or debug output into Git.
- Run npm test, npm run build and cargo test --locked --manifest-path src-tauri/Cargo.toml. For Windows integration, close QuestHUD, build debug with --features custom-protocol, then run node tests/native.mjs --unfinished and node tests/native.mjs. Use only a disposable debug profile. Release builds ignore QUESTHUD_TEST_PROFILE.
- Check zero partial writes on conflicts, restart persistence, widget consistency and a verified backup before deploying. Record remaining gaps in VALIDATION.md. Keep the public skill in skills/questhud in sync with protocol changes.

- Keep signing isolated in the main-only production-release job, without checkout or repository permissions. Only publication receives contents write. See RELEASING.md.

- Smart Schedule v2 lives in src-tauri/src/smart.rs. Keep previews read-only, transfer all split parts atomically and preserve protocol 1 compatibility. Version bumps run node tests/smart-ui.mjs against the debug executable with Playwright Chromium on a synthetic database. Run the separate native suites on a Windows desktop with WebView2 debugging available.
