"""Time Today -> Unfinished Tasks in hidden WebView2s on a marked profile."""
import argparse
import math
from pathlib import Path
import shutil
import sqlite3
import statistics
import subprocess

import engine
from forecast import database


def trial(source, exe, label):
    # Keep the exact same HTML, instrumentation and host for both engines.
    folder = source.parent / label
    folder.mkdir()
    (folder/'.questhud-lab').touch()
    with sqlite3.connect(source) as src, sqlite3.connect(folder/source.name) as db:
        src.backup(db)
    app = folder/'bundle'
    shutil.copytree(engine.EXE.parent, app)
    shutil.copyfile(exe, app/engine.EXE.name)
    result = subprocess.run([app/engine.EXE.name], timeout=90,
                            env=dict(engine.env, QUESTHUD_BLOOD_TEST=str(folder)))
    assert result.returncode == 0 and (folder/'ui.ok').exists(), folder
    prefix = '0 received !navigation:'
    samples = [float(row[len(prefix):]) for row in (folder/'trace').read_text(encoding='utf8', errors='replace').splitlines()
               if row.startswith(prefix)]
    assert len(samples) == 26, (folder, samples)
    measured = samples[2:]
    print(label, 'click to ten task rows, ms p50/p95', round(statistics.median(measured), 2),
          sorted(measured)[math.ceil(.95*len(measured))-1], 'trace', folder/'trace', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline', type=Path)
    parser.add_argument('--routines', type=int, default=100)
    parser.add_argument('--sessions', type=int, default=0)
    args = parser.parse_args()
    path = database(args.routines)
    engine.stop()
    with sqlite3.connect(path) as db:
        db.executemany('INSERT INTO records VALUES(?,?)', [
            ('prefs:lab', '{"navigation":true}'),
            ('layout:default', '{"layout":"Fusion"}'),
        ])
        db.executemany("INSERT INTO records VALUES(?,json_object('task',?,'elapsed',120000,"
                       "'day','2024-01-01','ranges',json('[]')))",
                       ((f's:hist{i}', f't{30 + i % 170:03}') for i in range(args.sessions)))
    if args.baseline:
        trial(path, args.baseline, 'before')
    trial(path, engine.EXE, 'candidate')
