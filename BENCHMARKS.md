# QuestHUD Windows benchmarks

The largest gain in this run came from forecasting. For 100 routines the median 30-day capacity query took 28.70 ms in Blood and 955.66 ms in Rust. The Unfinished list was essentially tied at the median and Blood was slower at p95.

## QuestHUD 0.4.5 on Windows x64

CLI elapsed time in milliseconds including process startup. Each pair uses 24 samples per app after two warm-ups. Launch order alternates. The fixture uses synthetic data. Lower times are better.

| Routines | Query | Rust median | Blood median | Rust p95 | Blood p95 | Rust median / Blood median |
|---:|---|---:|---:|---:|---:|---:|
| 100 | capacity30 | 955.66 | 28.70 | 1037.97 | 38.03 | 33.30× |
| 100 | agenda7 | 129.51 | 22.56 | 142.48 | 25.93 | 5.74× |
| 100 | suggest8 | 151.51 | 26.09 | 162.13 | 28.61 | 5.81× |
| 100 | unfinished | 20.50 | 20.65 | 21.98 | 32.00 | 0.99× |
| 100 | tasks | 20.50 | 19.15 | 21.85 | 20.62 | 1.07× |

| Query | Work measured |
|---|---|
| capacity30 | Forecast available time over 30 days |
| agenda7 | Read a seven-day agenda |
| suggest8 | Generate a balanced eight-day Smart Schedule for ten tasks |
| unfinished | Read the Unfinished list |
| tasks | Read the task list |

[Raw samples](benchmarks/windows-0.4.5.json) · [Benchmark script](native/tests/compare_main.py) · [Synthetic records](native/tests/forecast.py)

Both locally compiled v0.4.5 release candidates ran on the same Windows machine with Blood 0.0.29 and the Rust release profile. The harness times launch through process exit before parsing JSON, checks comparable results and verifies the database contents remain unchanged. p95 is the nearest-rank 95th percentile. Background load and process startup affect short reads. These numbers compare the two app implementations and include their different algorithms. They do not isolate compiler performance.

## Desktop navigation in the earlier comparison

| Today to Unfinished through layout | Rust median | Blood median | Rust p95 | Blood p95 |
|---|---:|---:|---:|---:|
| 100 routines | 143.20 ms | 11.55 ms | 192.40 ms | 12.80 ms |
| 20 routines and 10,000 prior time entries | 44.15 ms | 16.55 ms | 49.00 ms | 17.70 ms |

These are earlier hidden WebView2 measurements using the Rust 0.4.3 reference and instrumented Blood build. They exclude monitor presentation latency. See [methodology and limitations](VALIDATION.md#paired-observations).

## Reproduce the CLI comparison

Build both apps first using [the Windows instructions](README.md). Run this in the repository root with the Blood release files in artifacts/next.

```powershell
python -X utf8 native/tests/compare_main.py --main src-tauri/target/release/questhud-next.exe --routines 100 --only capacity30 agenda7 suggest8 tasks unfinished --report artifacts/benchmarks.md
```

On each main version bump, [GitHub Actions](https://github.com/AmirXeno/QuestHUD/actions/workflows/checks.yml) tests the same release candidates with 20 and 100 routines. Open the run summary for the table or download the benchmarks artifact for raw samples. Compare results within a run because hosted runner performance varies.
