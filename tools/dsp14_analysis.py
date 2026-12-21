"""Compare the DSP-14 renders and cross-check the stock bank against DSP-13."""
import csv
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import welch

RATE = 48000


def read(path):
    with open(path) as f:
        yield from csv.DictReader(f)


def write(path, records):
    with open(path, 'w') as f:
        w = csv.DictWriter(f, fieldnames=list(records[0]), lineterminator='\n')
        w.writeheader()
        w.writerows(records)


def sweep(root, out):
    stock = [r for r in read('calibration/dsp13/sweep.csv') if r['curve'] == 'stock']
    hybrid = list(read(root/'sweep.csv'))
    assert len(hybrid) == len(stock) == 495
    for a, b in zip(stock, hybrid):
        assert (a['raw'], a['res']) == (b['raw'], b['res'])
        assert np.isfinite(list(map(float, b.values()))).all()
        if int(b['raw']) <= 36 or int(b['raw']) == 164:
            assert all(np.isclose(float(a[k]), float(v)) for k, v in b.items())
        b['original_hz'] = a['hz']
    hz = np.array([float(r['hz']) for r in hybrid[::3]])
    assert (np.diff(hz) >= 0).all()
    write(out/'sweep.csv', hybrid)


def manifest(folder):
    records = {}
    for i in range(8):
        with open(folder/f'{i}.csv') as f:
            for key, name, trim, uni, invalid, guard, peak in csv.reader(f, escapechar='\\'):
                assert key not in records and int(invalid) == 0
                records[key] = (name, int(guard), float(peak))
    assert len(records) == 1540
    return records


def audio(root, variant, key):
    x = np.fromfile(root/variant/(key+'.raw'), '<f4').reshape(-1, 2)
    assert len(x) == RATE*3 and np.isfinite(x).all()
    return x


def db(power):
    return 10*np.log10(max(power, 1e-20))


def metrics(x):
    x = x.astype(float)
    freq, power = welch(x, RATE, nperseg=12000, axis=0)
    bass = power[(freq >= 20) & (freq < 150)].mean(axis=1).sum()*4
    return db(np.mean(x*x)), db(bass)


def bank(root, out):
    hp = {r['id']: int(r['hp']) for r in read(root/'map.csv')}
    manifests = [manifest(root/c) for c in 'ab']
    assert len(hp) == 770
    all_rows = []
    for name in ('factory', 'omom'):
        data = []
        for r in read('calibration/dsp13/'+name+'.csv'):
            key = r['id']+'_'+r['wheel']
            (na, ga, pa), (nb, gb, pb) = [m[key] for m in manifests]
            assert na == nb == r['name'] and ga == 0
            x, y = (audio(root, c, key) for c in 'ab')
            same = x.tobytes() == y.tobytes()
            control = hp[r['id']]
            if control <= 36 or control == 164:
                assert same, key
            a = db(np.mean(x.astype(float)**2))
            assert abs(a-float(r['stock_rms'])) < .00001, key
            bass = float(r['stock_bass'])
            b, low = (a, bass) if same else metrics(y)
            data.append(dict(id=r['id'], wheel=r['wheel'], name=na, hp=control,
                             identical=int(same), stock_rms=round(a, 6), hybrid_rms=round(b, 6),
                             delta=round(b-a, 6), stock_bass=bass, hybrid_bass=round(low, 6),
                             bass_delta=round(low-bass, 6), peak_db=round(db(pb*pb), 6),
                             protected_frames=gb))
        write(out/(name+'.csv'), data)
        all_rows.extend(data)
    assert len(all_rows) == 1540
    for label, predicate in [
        ('identical', lambda r: r['identical']),
        ('rescued', lambda r: r['stock_rms'] < -60 <= r['hybrid_rms']),
        ('new quiet', lambda r: r['hybrid_rms'] < -60 <= r['stock_rms']),
        ('other changes', lambda r: r['stock_rms'] >= -60 and abs(r['delta']) >= 3),
        ('bass losses', lambda r: r['stock_bass'] > -60 and r['bass_delta'] <= -3),
        ('protected', lambda r: r['protected_frames'])]:
        selected = [r for r in all_rows if predicate(r)]
        print(label, len(selected), 'takes', len({r['id'] for r in selected}), 'programs')
    print('Max peak', max(r['peak_db'] for r in all_rows))


def listen(root, path):
    clips = []
    for key in ('factory_482_0', 'omom_214_0', 'omom_15_0'):
        for c in 'ab':
            x = audio(root, c, key).astype(float)
            x[-480:] *= np.linspace(1, 0, 480)[:, None]
            clips.extend([x/np.sqrt(np.mean(x*x)), np.zeros((RATE//2, 2))])
    x = np.concatenate(clips[:-1])
    wavfile.write(path, RATE, np.rint(x*(29000/abs(x).max())).astype('<i2'))


if __name__ == '__main__':
    root, out, demo = map(Path, sys.argv[1:])
    if root.resolve() == out.resolve():
        raise ValueError("Use a separate output directory for the report")
    out.mkdir(exist_ok=True, parents=True)
    sweep(root, out)
    bank(root, out)
    listen(root, demo)
