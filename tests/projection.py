"""Estimate changed-frame costs from measured I2C writes and real driver traces."""
from collections import defaultdict
from pathlib import Path
import csv
import os
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / 'firmware/ESPKeychain'
OUT = ROOT / 'firmware/benchmarks'


def fit(rows):
    # Least squares: time = intercept + per_byte * bytes + per_span * spans.
    # Use all writes except address-only probes. Reserve in-game transfers for
    # cross-checks. Weight each pattern equally regardless of repetition count.
    data = [(float(r['bytes']), float(r['spans']), float(r['mean']))
            for r in rows if r['group']=='display' and float(r['spans'])>0]
    x, y, z = map(statistics.mean, zip(*data))
    centered = [(b-x, s-y, t-z) for b,s,t in data]
    def dot(i,j):
        return sum(row[i]*row[j] for row in centered)
    det = dot(0,0)*dot(1,1)-dot(0,1)**2
    per_byte = (dot(0,2)*dot(1,1)-dot(1,2)*dot(0,1))/det
    per_span = (dot(1,2)*dot(0,0)-dot(0,2)*dot(0,1))/det
    return z-x*per_byte-y*per_span, per_byte, per_span


def simulate():
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'sprites'
        subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra',
                        '-Werror','-I',ROOT/'tests','-I',SKETCH, ROOT/'tests/sprites.cpp',
                        SKETCH/'Devices.cpp','-o',exe],check=True)
        frames = subprocess.check_output([exe],text=True)
    return [tuple(map(int,f.split())) for f in frames.splitlines()]


def main():
    with (OUT/'measurements.csv').open() as f:
        rows=list(csv.DictReader(f))
    a,b,c=fit(rows)
    print(f'Estimated OLED driver time in us = {a:.3f} + {b:.3f} * bytes + {c:.3f} * writes')
    error = [abs(float(r['mean'])-(a+b*float(r['bytes'])+c*float(r['spans'])))
             for r in rows if r['group']=='transfer']
    print(f'Max absolute error on held-out mean game transfers: {max(error):.2f} us')
    sets=defaultdict(list)
    for n,size,writes in simulate():
        sets[n].append(a+b*size+c*writes)
    with (OUT/'sprites.csv').open('w',newline='') as out:
        table=csv.writer(out)
        table.writerow(['discs','frames','mean_predicted_ms','p95_predicted_ms','max_predicted_ms'])
        for n,values in sets.items():
            vs=sorted(values)
            assert len(vs)==480
            line=[n,len(vs)]+[round(t/1000,3) for t in (statistics.mean(vs), vs[455], vs[-1])]
            print(*line)
            table.writerow(line)


if __name__=='__main__':
    main()
