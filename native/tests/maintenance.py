"""Exercise idle and active pulses independently from the minute maintenance work."""
import argparse
import sqlite3
import uuid
from pathlib import Path

import engine
from forecast import contents, database
from measure import sample


def run():
    path = database(100)
    try:
        with sqlite3.connect(path) as db:
            db.executemany('INSERT INTO records VALUES(?,?)',
                           ((f'timer:past{i}', '{"status":"finished"}') for i in range(500)))
        for n in range(3):
            if n:
                engine.act('timer', id=f't00{n}', mode='countdown', minutes=60, parallel=True)
            engine.req('pulse')
            before = contents(path)
            rev = engine.snap()['rev']
            pulses = sample(200, lambda _: engine.req('pulse'))
            ticks = sample(40, lambda _: engine.req('dispatch', rev=rev, op=uuid.uuid4().hex,
                                                    action={'type': 'tick'}))
            assert contents(path) == before
            print(n, 'running timers, pulse p50/p95', pulses['p50'], pulses['p95'],
                  'tick p50/p95', ticks['p50'], ticks['p95'])
        engine.act('pauseAll')
        rows = engine.snap()['rows']
        assert all(rows[f'timer:t00{n}']['status'] == 'paused' for n in (1, 2))
        assert rows['timer:past0'] == {'status': 'finished'}
        print('PASS no idle writes, parallel countdowns and clean pause')
    finally:
        engine.stop()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', type=Path, default=engine.EXE)
    engine.EXE = parser.parse_args().exe.resolve(strict=True)
    run()
