"""Measure full loads and lists before client JSON parsing, on the same data."""
import argparse
import json
from pathlib import Path
import sqlite3
import time

import engine
from calendar_checks import compare
from compare_main import stats
from forecast import contents, database, paired_owner


def run(previous):
    path = database(0)
    old = None
    try:
        with sqlite3.connect(path) as db:
            db.executemany('INSERT INTO records VALUES(?,?)', (
                (f't:h{i:05}', json.dumps(dict(title='Bench '+str(i), estimate=35,
                                               priority='Normal', board='main', column='Ready')))
                for i in range(9800)))
            db.executemany('INSERT INTO records VALUES(?,?)', (
                (f's:h{i:05}', json.dumps(dict(task=f'h{i:05}', day='2022-07-21', elapsed=65000)))
                for i in range(9800)))
        before = contents(path)
        old = paired_owner(path, previous)
        out = {}
        for cmd in ('load', 'tasks', 'projects', 'routines', 'view'):
            expected = engine.exchange(old, dict(cmd=cmd))
            compare(engine.req(cmd), expected, cmd)
            if cmd in ('projects', 'routines'):
                continue
            request = json.dumps(dict(cmd=cmd))+'\n'
            times = [[], []]
            for rep in range(42):
                for idx in ([0, 1] if rep % 2 else [1, 0]):
                    owner = (old, engine.p)[idx]
                    start = time.perf_counter_ns()
                    owner.stdin.write(request)
                    owner.stdin.flush()
                    line = owner.stdout.readline()
                    elapsed = (time.perf_counter_ns() - start)/1e6
                    assert line.startswith('{') and 'error' not in line[:25]
                    if rep >= 2:
                        times[idx].append(elapsed)
            out[cmd] = times
            print(cmd, 'previous/current p50 p95 ms', stats(times[0]), stats(times[1]), flush=True)
        assert contents(path) == before == contents(path.parent/'before'/path.name)
        (engine.ROOT/'artifacts/large-read.json').write_text(json.dumps(out), encoding='utf8')
    finally:
        engine.stop()
        if old:
            old.stdin.close()
            assert old.wait(10) == 0


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--previous', type=Path, required=True)
    run(parser.parse_args().previous.resolve(strict=True))
