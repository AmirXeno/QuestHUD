"""Compare calendar queries on identical, disposable records. No installed profile."""
import argparse
import datetime as dt
import json
import math
from pathlib import Path
import sqlite3
import statistics
import subprocess as sp
import sys
import threading
import time
import uuid

import engine

ROOT = engine.ROOT
sys.path.insert(0, str(ROOT / 'artifacts/python'))


def fixture(count):
    # Keep the tracking boundary far from the benchmark, including before 04:00.
    now = dt.datetime.now()
    boundary = (now.hour + 12) % 24
    today = (now - dt.timedelta(hours=boundary)).date()
    day = lambda n: (today + dt.timedelta(days=n)).isoformat()
    rows = {
        'prefs:general': dict(boundary=boundary, availability=[8, 6.5, 7, 8, 9, 3, 5], notifications=False),
        'off:x': dict(start=day(3), end=day(4)),
        'off:y': dict(start=day(4), end=day(5)),
        'off:old': dict(start=day(0), end=day(1), removed=True),
        'routine:paused': dict(state='paused', title='Paused', start=day(-1), minutes=999),
    }
    for i in range(200):
        key = f't{i:03}'
        rows['t:'+key] = dict(title='Task '+key, estimate=30, priority='Normal', board='main', column='Ready')
        if i < 30:
            d = day(i-10)
            rows[f'a:{d}:{key}'] = dict(day=d, task=key, minutes=15 if i % 2 else 75)
    for i in range(count):
        rid = f'r{i:03}'
        policy = ['habit', 'independent', 'consolidate', 'after'][i % 4]
        repeat = ['daily', 'weekdays', 'interval', 'selected', 'weekly'][(i // 4) % 5]
        rows['routine:'+rid] = dict(
            title='Routine '+rid, state='active', start=day(-8), last=day(-2 if i % 3 else 0),
            policy=policy, repeat=repeat, days=[0, 2, 5], weekday=2, every=3,
            minutes=[15, 60, 10, 25][i % 4], next=day(2), end=day(40) if i % 7 == 1 else '',
        )
        if i % 8 == 2:
            rows['t:pending-'+rid] = dict(title='Pending', routine=rid)
    return day(0), rows


def database(count):
    folder = engine.home / (str(count)+'-'+uuid.uuid4().hex)
    folder.mkdir()
    (folder/'.questhud-lab').touch()
    engine.env.update(QUESTHUD_BLOOD_TEST=str(folder), QUESTHUD_TEST_PROFILE=str(folder))
    engine.start()
    engine.stop()
    path = folder/'questhud.sqlite'
    today, rows = fixture(count)
    with sqlite3.connect(path) as db:
        db.executemany('INSERT INTO records VALUES(?,?)',
                       ((k, json.dumps(v)) for k, v in rows.items()))
    engine.start()  # Perform normal recovery once, before timing reads.
    assert engine.req('tasks')['today'] == today
    return path


def contents(path):
    with sqlite3.connect(path) as db:
        return [db.execute('SELECT * FROM '+table+' ORDER BY 1').fetchall()
                for table in ('records', 'events', 'legacy', 'sync_seen', 'sync_heads')]


def queries(days):
    for n in days:
        yield f'capacity{n}', dict(cmd='capacity', days=n)
    yield 'agenda7', dict(cmd='agenda', days=7)
    yield 'view8', dict(cmd='view', horizon=8)
    yield 'suggest8', dict(cmd='suggest', horizon=8, strategy='balanced',
                           ids=[f't{i:03}' for i in range(10)])
    yield 'unfinished', dict(cmd='unfinished')
    yield 'tasks', dict(cmd='tasks')


def paired_owner(path, exe):
    folder = path.parent/'before'
    folder.mkdir()
    (folder/'.questhud-lab').touch()
    with sqlite3.connect(path) as src, sqlite3.connect(folder/path.name) as dest:
        src.backup(dest)
    return sp.Popen([exe, '--pipe'], stdin=sp.PIPE, stdout=sp.PIPE,
                    text=True, encoding='utf8', env=dict(engine.env, QUESTHUD_BLOOD_TEST=str(folder)))


def sample_memory(procs, peaks, stop):
    # Run separately from the latency experiment. Windows working set
    # queries add overhead and very short-lived allocations may be missed.
    while not stop.wait(.002):
        for j, proc in enumerate(procs):
            peaks[j] = max(peaks[j], proc.memory_full_info().uss)


def benchmark(args):
    import psutil
    output = {}
    for count in args.routines:
        path = database(count)
        owners = [(engine.EXE, engine.p)]
        try:
            before = contents(path)
            if args.baseline:
                owners.append((args.baseline, paired_owner(path, args.baseline)))
                assert engine.exchange(owners[1][1], dict(cmd='load')) == engine.snap()
            procs = [psutil.Process(p.pid) for _, p in owners]
            for label, q in queries(args.days):
                if args.only and label not in args.only:
                    continue
                for mode in args.mode:
                    samples = [[] for _ in owners]
                    indices = list(range(len(owners)))
                    sampler = None
                    if args.sample_uss and mode == 'pipe':
                        peaks = [p.memory_full_info().uss for p in procs]
                        stop = threading.Event()
                        sampler = threading.Thread(target=sample_memory, args=(procs, peaks, stop), daemon=True)
                        sampler.start()
                    for i in range(-args.warmup, args.samples):
                        if i == 0:
                            cpu = [p.cpu_times() for p in procs]
                        for j in indices:
                            exe, process = owners[j]
                            start = time.perf_counter_ns()
                            # Both one-shot CLIs read the very same WAL database.
                            out = engine.exchange(process, q) if mode == 'pipe' else engine.cli(exe, **q)
                            elapsed = (time.perf_counter_ns()-start)/1e6
                            assert 'error' not in out, out
                            if i >= 0:
                                samples[j].append(round(elapsed, 3))
                        indices.reverse()
                    if sampler:
                        stop.set()
                        sampler.join()
                    for j, times in enumerate(samples):
                        key = f'{count}/{mode}/{label}' + ('/before' if j else '')
                        stats = dict(p50=round(statistics.median(times), 3),
                                     p95=sorted(times)[math.ceil(.95*len(times))-1])
                        if mode == 'pipe':
                            end = procs[j].cpu_times()
                            total = end.user+end.system-cpu[j].user-cpu[j].system
                            stats.update(cpu_ms=round(1000*total, 2),
                                         uss_mib=round(procs[j].memory_full_info().uss/2**20, 2))
                            if sampler:
                                stats['sampled_peak_uss_mib'] = round(max(peaks[j]/2**20, stats['uss_mib']), 2)
                        print(key, stats, flush=True)
                        output[key] = dict(**stats, samples=times)
                    args.output.write_text(json.dumps(output, indent=2), encoding='utf8')
            assert contents(path) == before, 'forecast changed persistent state'
            if args.baseline:
                assert contents(path.parent/'before'/path.name) == before
        finally:
            engine.stop()
            for _, p in owners[1:]:
                p.stdin.close()
                assert p.wait(10) == 0


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', type=Path, default=engine.EXE)
    parser.add_argument('--baseline', type=Path, help='alternate with an earlier full Blood build')
    parser.add_argument('--routines', nargs='+', type=int, default=[0, 20, 100])
    parser.add_argument('--days', nargs='+', type=int, default=[1, 7, 8, 30, 90])
    parser.add_argument('--samples', type=int, default=20)
    parser.add_argument('--warmup', type=int, default=2)
    parser.add_argument('--sample-uss', action='store_true', help='sample pipe owner memory, including warmup')
    parser.add_argument('--mode', nargs='+', choices=['pipe','cli'], default=['pipe', 'cli'])
    parser.add_argument('--only', nargs='+')
    parser.add_argument('--output', type=Path, default=engine.home/'timings.json')
    args = parser.parse_args()
    if args.samples <= 0 or args.warmup < 0:
        parser.error('samples must be positive and warmup non-negative')
    if args.baseline:
        args.baseline = args.baseline.resolve(strict=True)
    engine.EXE = args.exe.resolve(strict=True)
    print(engine.EXE, args.output, flush=True)
    benchmark(args)
