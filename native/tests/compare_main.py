"""Compare a release build of the current Rust CLI with Blood on identical records."""
import argparse
import json
import math
from pathlib import Path
import sqlite3
import statistics
import subprocess
import time

import engine
from calendar_checks import compare
from forecast import contents, database, queries


def stats(samples):
    return [round(statistics.median(samples), 2),
            round(sorted(samples)[math.ceil(.95 * len(samples)) - 1], 2)]


def trial(count, rust, samples, only):
    source = database(count)
    engine.stop()
    # The release CLI reads LOCALAPPDATA, whereas debug reads QUESTHUD_TEST_PROFILE.
    # Point both resolutions at the same marked copy before starting either CLI.
    folder = source.parent/'local.questhud.next'
    folder.mkdir()
    (folder/'.questhud-lab').touch()
    path = folder/source.name
    with sqlite3.connect(source) as src, sqlite3.connect(path) as dst:
        src.backup(dst)
    env = dict(engine.env, LOCALAPPDATA=str(source.parent), QUESTHUD_TEST_PROFILE=str(folder),
               QUESTHUD_BLOOD_TEST=str(folder))
    before = contents(path)
    output = {}
    for label, q in queries([30, 90]):
        if only and label not in only:
            continue
        data = json.dumps(q).encode() + b'\n'
        times = [[], []]
        for i in range(-2, samples):
            responses = [None, None]
            for index in ([0, 1] if i % 2 else [1, 0]):
                exe = (rust, engine.EXE)[index]
                start = time.perf_counter_ns()
                reply = subprocess.check_output([exe, '--questhud-json'], input=data,
                                                env=env, timeout=60)
                elapsed = (time.perf_counter_ns() - start) / 1e6
                responses[index] = json.loads(reply)
                assert 'error' not in responses[index], responses[index]
                if i >= 0:
                    times[index].append(round(elapsed, 3))
            compare(responses[1], responses[0], (label, count, i), rust=True)
        print(count, label, 'Rust / Blood p50 p95 ms', *(stats(t) for t in times), flush=True)
        output[label] = dict(rust=times[0], blood=times[1])
    assert contents(path) == before
    return output


def report(out, samples):
    version = json.loads((engine.ROOT / 'package.json').read_text())['version']
    lines = [
        f'## QuestHUD {version} on Windows x64',
        '',
        f'CLI elapsed time in milliseconds including process startup. Each pair uses '
        f'{samples} samples per app after two warm-ups. Launch order alternates. '
        'The fixture uses synthetic data. Lower times are better.',
        '',
        '| Routines | Query | Rust median | Blood median | Rust p95 | Blood p95 | Rust median / Blood median |',
        '|---:|---|---:|---:|---:|---:|---:|',
    ]
    for count, results in out.items():
        for label, pair in results.items():
            r, rp = stats(pair['rust'])
            b, bp = stats(pair['blood'])
            lines.append(f'| {count} | {label} | {r:.2f} | {b:.2f} | {rp:.2f} | {bp:.2f} | {r/b:.2f}× |')
    return '\n'.join(lines) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--samples', type=int, default=24)
    parser.add_argument('--routines', type=int, nargs='+', default=[20, 100])
    parser.add_argument('--only', nargs='+')
    parser.add_argument('--output', type=Path, default=engine.ROOT/'artifacts/paired-main.json')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.samples < 1:
        parser.error('--samples must be positive')
    out = {n: trial(n, args.main.resolve(strict=True), args.samples, args.only) for n in args.routines}
    args.output.write_text(json.dumps(out, indent=2), encoding='utf8')
    if args.report:
        args.report.write_text(report(out, args.samples), encoding='utf8')
