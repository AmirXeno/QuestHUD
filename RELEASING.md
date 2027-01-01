# Windows x64 releases

## Experimental Blood builds

Run native/build.ps1, the checks in README.md and native/package.ps1. Local ZIPs are unsigned evaluation builds. The Windows x64 evaluation package uses the separate prerelease tag `blood-native-v0.4.3-preview.1`. That historical prerelease stays separate. Starting with v0.4.4, the main workflow builds both packages, signs them separately and publishes all four files together. Use the automatic workflow for dual releases. The historical manual Rust-only procedure cannot service Blood clients. The preview updater checks the latest release of repository ID 1277500860 for QuestHUD-Blood-win-x64.zip and its .sig. It pins the repository URL and the public key from src-tauri/src/release.pub. Its detached Ed25519 signature covers UTF-8 text `QuestHUD-Blood/windows-x64/vX.Y.Z`, a single LF and the lowercase SHA-256 hex digest of the ZIP, without a trailing newline. Version constants in the updater, Blood package and CLI must agree with package.json before a release. Verify the complete signed upgrade, interruption and rollback path in a disposable Windows environment before using this channel. The following procedure is for the stable reference only.


Use a trusted checkout of the reviewed main commit on the Windows release machine. Use PowerShell 7, Node, Rust and the Tauri Windows prerequisites. The public verification key ships in the app. The signing key in $HOME\.questhud-release\ed25519.dpapi is protected by the release user's Windows credentials. Never commit or upload it. Keep a protected recovery backup of the release identity and Windows profile. The -Initialize switch is for first setup only. Losing the key requires distributing a new trusted bootstrap binary manually.

1. Before merging, set the same increasing X.Y.Z in package.json, package-lock.json, src-tauri/tauri.conf.json, Cargo.toml and Cargo.lock. Keep the profile identifier unchanged. Check upgrade and rollback on a disposable profile for any schema changes.
2. On the merged commit, run each command below and stop on failure. Sign only the binary built from that commit.

~~~powershell
npm ci
npm test
npm run build
cargo test --locked --manifest-path src-tauri/Cargo.toml
cargo build --locked --manifest-path src-tauri/Cargo.toml --release --features custom-protocol
New-Item -ItemType Directory -Force artifacts | Out-Null
Copy-Item src-tauri/target/release/questhud-next.exe artifacts/QuestHUD-Next.exe
./scripts/sign-release.ps1 -Executable artifacts/QuestHUD-Next.exe
$tag = 'v' + (Get-Content src-tauri/tauri.conf.json -Raw | ConvertFrom-Json).version
gh release create $tag artifacts/QuestHUD-Next.exe artifacts/QuestHUD-Next.exe.sig --repo (gh repo view --json nameWithOwner --jq .nameWithOwner) --target (git rev-parse HEAD) --generate-notes --latest
cargo test --locked --manifest-path src-tauri/Cargo.toml check_public_release -- --ignored --nocapture
~~~

If CARGO_TARGET_DIR is set, copy from its release subfolder. Confirm the test prints published=true. Check from an older build in a disposable Windows profile, then verify restart, tasks and a pre-update backup. The detached Ed25519 signature covers the platform, version and executable SHA-256. It is separate from Windows Authenticode. Never reuse a tag or replace published assets. If an update fails, withdraw it and ship a higher fixed version. See [recovery](RECOVERY.md).

## Automatic releases

Update the Rust, npm and native versions together as checked by scripts/release-version.mjs and merge to main. Checks compare against the pre-push main SHA, including multi-commit pushes. Every main push with a higher stable version can publish, so restrict main writes and review workflow and dependency changes carefully.

The read-only Windows job runs tests and builds the candidate. A separate Ubuntu job restricted to main in the production-release environment signs the same-run executable with QUESTHUD_ED25519_PKCS8 (base64 PKCS8 DER). It has no repository permissions, checks the embedded public identity and never checks out or runs project code. Only the final job has contents write access. It refuses duplicate or older versions, publishes both signed pairs and compares public downloads with the signed bytes. No workstation task is required.

Keep the environment restricted to main, pin action SHAs, and retain the encrypted local recovery key. Never print the secret or add it to a file in the repository. To reprovision, pass the recovered identity via stdin to gh secret set in this environment from the trusted signing account. Keep the public key in the workflow and release.pub identical. Rotating the identity without a transition breaks existing clients.

Check Actions for failed jobs. Retry a transient failure only after checking releases, tags and drafts. For an existing release verify the tag SHA and run check_public_release from its source. For a broken release follow RECOVERY.md and ship a higher version. Disable the workflow to pause publishing. The manual procedure above remains available. Do not run a second publisher.

## Repository transition

The public repository is [AmirXeno/QuestHUD](https://github.com/AmirXeno/QuestHUD), ID 1277500860. Version 0.4.2 was published under the former name. Keep the old name free for redirects. Existing clones can use git remote set-url origin https://github.com/AmirXeno/QuestHUD.git.

Preserve the application identifier, signature format and production-release environment. Check the latest stable asset pair with cargo test --locked --manifest-path src-tauri/Cargo.toml verify_live_bridge_source -- --ignored --nocapture. If a release check fails, verify the repository ID, allowed release pages and signed assets before publishing a fix. See [recovery](RECOVERY.md) for older clients.
