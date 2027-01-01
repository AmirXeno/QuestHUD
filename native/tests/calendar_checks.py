"""Read-only projection invariants, with optional Rust and previous Blood comparison."""
import argparse
import datetime as dt
import json
import random
import sqlite3
import subprocess as sp
from pathlib import Path

import engine
from forecast import contents, database, paired_owner, queries


def external(exe, q):
    # The full Rust debug CLI honors QUESTHUD_TEST_PROFILE. Keep even its
    # production fallback inside this marked folder. reference.exe is lab-only.
    env = dict(engine.env, LOCALAPPDATA=engine.env['QUESTHUD_BLOOD_TEST'])
    reply = sp.check_output([exe, '--questhud-json'], input=json.dumps(q).encode(),
                            env=env, timeout=180)
    out = json.loads(reply)
    assert 'error' not in out, out
    return out


def comparable(out, rust):
    if rust:
        for item in out.get('items', []):
            assert not item.pop('afterToday', False)  # no submitted Missed in this corpus
        for m in out.get('proposal', {}).get('moves', []):
            m.pop('why')  # different explanation text, compare concrete moves
    return out


def compare(actual, other, label, rust=False):
    if 'days' in actual:
        # Consecutive processes can straddle the minute. Check the difference
        # explicitly before comparing every other field, including budgets.
        a = actual['days'][0]['remainingToday']
        b = other['days'][0]['remainingToday']
        assert abs(a-b) <= 1, (label, a, b)
        other['days'][0]['remainingToday'] = a
    assert comparable(actual, rust) == comparable(other, rust), label


def matrix(count, old, rust):
    path = database(count)
    try:
        before = contents(path)
        checks = list(queries([1, 7, 8, 30, 90]))
        checks += [('agenda90', dict(cmd='agenda', days=90))]
        checks += [(strategy, dict(cmd='suggest', strategy=strategy, horizon=30,
                                    ids=['t000', 't001'], reduced=[1, 4], rest=[6]))
                   for strategy in ['asap', 'deadline']]
        for label, q in checks:
            actual = engine.req(**q)
            compare(actual, engine.cli(**q), (count, 'cli', label))
            if old:
                previous = external(old, q)
                # Old SQLite traversal followed insertion order. New agendas
                # must match Rust's ordered appointment keys exactly.
                for row in previous.get('days', []):
                    row['tasks'].sort(key=lambda t: t['id'])
                compare(actual, previous, (count, 'previous', label))
            if rust:
                compare(actual, external(rust, q), (count, 'Rust', label), rust=True)
        assert 'error' in engine.raw(cmd='suggest', strategy='invalid', horizon=30)
        assert 'error' in engine.raw(cmd='suggest', strategy='balanced', ids=['unknown'])
        assert engine.req('suggest', strategy='balanced', ids=[])['proposal']['moves'] == []
        assert 'error' in engine.raw(cmd='view', horizon=91)
        assert len(engine.req('view')['days']) == 8
        assert contents(path) == before
        print('PASS', count, 'routines,', len(checks), 'queries, unchanged database', flush=True)
    finally:
        engine.stop()


def schedule_cases(previous):
    """Compare whole-day and split placements under varying deadline pressure."""
    path = database(0)
    owner = None
    try:
        today = dt.date.fromisoformat(engine.req('tasks')['today'])
        ids = [f't{i:03}' for i in range(10)]
        estimates = [1, 30, 59, 60, 61, 120, 240, 420, 900, 1800]
        with sqlite3.connect(path) as db:
            for i, task in enumerate(ids):
                due = today + dt.timedelta(days=[-2, 1, 4, 9][i % 4])
                db.execute("UPDATE records SET body=json_set(body,'$.due',?,'$.estimate',?) WHERE k=?",
                           (due.isoformat() if i % 3 else '', estimates[i], 't:'+task))
        before = contents(path)
        owner = paired_owner(path, previous)
        assert engine.exchange(owner, dict(cmd='load')) == engine.snap()
        rng = random.Random(678)
        split = late = 0
        for i in range(96):
            q = dict(cmd='suggest', ids=rng.sample(ids, rng.randrange(1, 11)),
                     strategy=['', 'asap', 'balanced', 'deadline'][i % 4],
                     horizon=rng.choice([1, 2, 7, 8, 15, 30]), reduced=rng.sample(range(7), 2),
                     rest=rng.sample(range(7), 1), split=bool(rng.randrange(2)),
                     minimum=rng.choice([1, 15, 30, 59, 120]), maxMajor=rng.randrange(1, 5),
                     utilization=rng.randrange(35, 101), reduction=rng.randrange(101))
            actual = engine.req(**q)
            compare(actual, engine.exchange(owner, q), (i, q))
            for move in actual['proposal']['moves']:
                split += move['parts'] > 1
                late += 'Past deadline' in move['why']
        assert split and late
        assert contents(path) == before == contents(path.parent/'before'/path.name)
        print('PASS 96 paired schedules, split parts', split, 'late placements', late)
    finally:
        engine.stop()
        if owner:
            owner.stdin.close()
            assert owner.wait(10) == 0


def edges():
    # These are local wall-clock seconds as consumed by the tracking boundary.
    # Exercise spring and autumn clock changes without changing the PC timezone.
    for stamp, expected, remaining in [
        ('2028-03-01T03:59:00', '2028-02-29', 1),
        ('2028-03-01T04:00:00', '2028-03-01', 1440),
        ('2027-03-14T01:59:00', '2027-03-13', 121),
        ('2027-03-14T03:00:00', '2027-03-13', 60),
        ('2027-11-07T01:30:00', '2027-11-06', 150),
    ]:
        seconds = int(dt.datetime.fromisoformat(stamp+'+00:00').timestamp())
        engine.env.update(QH_LAB_LOCAL_SECONDS=str(seconds), QUESTHUD_BLOOD_TEST=str(engine.home))
        engine.start()
        try:
            first = engine.req('capacity', days=1)['days'][0]
            assert (first['day'], first['remainingToday']) == (expected, remaining), first
        finally:
            engine.stop()
    engine.env.pop('QH_LAB_LOCAL_SECONDS')
    print('PASS leap day, 04:00 boundary and simulated clock changes')

    path = database(0)
    try:
        today = dt.date.fromisoformat(engine.req('tasks')['today'])
        day = lambda n: (today+dt.timedelta(days=n)).isoformat()
        def routine(policy, **values):
            return dict(title='Test', policy=policy, state='active', start=day(-3),
                        repeat='daily', minutes=60, **values)

        # Insert after recovery to exercise a stale snapshot, such as the
        # offline CLI sees when the desktop has not run for several days.
        rows = {
            'routine:daily': routine('habit', trashGaps=[[day(1), day(2)]]),
            'routine:old': routine('consolidate'),
            'routine:wait': routine('after', next=day(3)),
            'routine:open': routine('after', next=day(0)),
            't:open': dict(title='Open', routine='open'),
            'routine:again': routine('consolidate', last=day(-1)),
            't:done': dict(title='Done', routine='again', done=123),
            't:hidden': dict(title='Hidden', routine='again', suppressed=True),
            'routine:repeat': routine('independent', end=day(2)),
            'occ:repeat:'+day(1): dict(task='existing'),
            't:existing': dict(title='Existing', routine='repeat'),
            f'a:{day(1)}:existing': dict(day=day(1), task='existing', minutes=17),
            f'a:{day(2)}:t100': dict(day=day(2), task='t100', minutes=100, purged=True),
        }
        with sqlite3.connect(path) as db:
            db.executemany('INSERT INTO records VALUES(?,?)', ((k, json.dumps(v)) for k,v in rows.items()))
        before = contents(path)
        agenda = engine.req('agenda', days=8)
        compare(agenda, engine.cli(cmd='agenda', days=8), 'stale')
        for i, row in enumerate(agenda['days']):
            ids = [t['id'] for t in row['tasks']]
            want = {f't{i+10:03}'}
            if i in (0, 2, 6, 7):
                want.add('occ-daily-'+day(i))
            if i == 0:
                want.add('occ-again-'+day(i))
            if i == 6:
                want.add('occ-wait-'+day(i))
            if i <= 2:
                want.add('existing' if i == 1 else 'occ-repeat-'+day(i))
            assert ids == sorted(want), (i, ids, want)
            assert row['booked'] == sum(t['minutes'] for t in row['tasks'])
            assert row['major'] == sum(t['minutes'] >= 60 for t in row['tasks'])
        assert contents(path) == before
        with sqlite3.connect(path) as db:
            db.execute("UPDATE records SET body=json_set(body,'$.start','1800-01-01') WHERE k='routine:old'")
        bad = contents(path)
        assert 'error' in engine.raw(cmd='capacity', days=30)
        assert contents(path) == bad
        print('PASS stale templates, time off, pending, duplicate, trash gaps and failed projection')
    finally:
        engine.stop()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--previous', type=Path)
    parser.add_argument('--rust', action='store_true')
    args = parser.parse_args()
    rust = engine.ROOT/'src-tauri/target/debug/questhud-next.exe' if args.rust else None
    edges()
    if args.previous:
        schedule_cases(args.previous.resolve(strict=True))
    for n in (0, 20, 100):
        matrix(n, args.previous, rust)
    print('PASS calendar comparison', 'Rust' if rust else '', 'previous Blood' if args.previous else '')
