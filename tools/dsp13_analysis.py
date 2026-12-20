"""DSP-13. Run from the repository root after the bank and probe scripts."""
import csv
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import welch

root, out, demo = map(Path, sys.argv[1:])
out.mkdir(exist_ok=True)
curves = ('stock', 'mid', 'ref')
rate = 48000


def rows(path):
    with open(path) as f:
        yield from csv.DictReader(f)


def raw(path):
    x = np.fromfile(path, '<f4').reshape(-1, 2).astype(float)
    assert np.isfinite(x).all()
    return x


def db(power):
    return 10*np.log10(np.maximum(power, 1e-20))


def spectrum(x):
    # Channel powers, including stereo differences. No mono fold-down.
    f, power = welch(x, rate, nperseg=12000, axis=0)
    return f, power.mean(axis=1)*4


def bands(x):
    f, power = spectrum(x)
    edges = [20, 150, 500, 2000, 8000, 16000]
    energy = np.array([power[(f >= lo) & (f < hi)].sum()
                       for lo, hi in zip(edges, edges[1:])])
    return db(energy/energy.sum())


def references():
    with (out/'references.csv').open('w') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow('case,trust,hp,curve,b20,b150,b500,b2000,b8000,mae_db'.split(','))
        for r in rows('calibration/recovered_reference_suite_v019.csv'):
            case = r['case_id']
            sr, x = wavfile.read(Path('calibration')/r['reference'])
            assert sr == rate
            target = bands(x.astype(float).reshape(len(x), -1))
            w.writerow([case, r['trust'], '', 'recording', *target.round(3), ''])
            for c in curves:
                hp = int((root/c/(case+'.hp')).read_text())
                start = round(rate*float(r['candidate_start_s']))
                y = raw(root/c/(case+'.raw'))[start:start+len(x)]
                assert len(x) == len(y)
                values = bands(y)
                w.writerow([case, r['trust'], hp, c, *values.round(3),
                            round(abs(values-target).mean(), 3)])


def sweep():
    with (out/'sweep.csv').open('w') as f:
        w = csv.writer(f, lineterminator='\n')
        for c in curves:
            data = list(rows(root/c/'sweep.csv'))
            assert len(data) == 495
            if c == 'stock':
                w.writerow(['curve', *data[0]])
            for i, r in enumerate(data):
                assert int(r['raw']) == i//3 and float(r['res']) == (i%3)/2
                a = 8.1757989156*2**((i//3)/12)
                b = 40*500**((i//3/164)**4)
                expected = dict(stock=a, mid=np.sqrt(a*b), ref=b)[c]
                assert np.isclose(float(r['hz']), min(expected, 43200))
                assert np.isfinite(list(map(float, r.values()))).all()
                w.writerow([c, *r.values()])


def bank(c):
    result = {}
    for shard in range(8):
        with (root/c/f'{shard}.csv').open() as f:
            for key, name, trim, uni, invalid, changed, peak in csv.reader(f, escapechar='\\'):
                assert key not in result and int(invalid) == 0
                x = raw(root/c/(key+'.raw'))
                assert len(x) == 3*rate
                freq, power = spectrum(x)
                bass = db(power[(freq >= 20) & (freq < 150)].sum())
                result[key] = (name, db(np.mean(x*x)), bass, int(changed), db(float(peak)**2))
    assert len(result) == 1540
    return result


def verify(data):
    original = {}
    for name in ('factory', 'omom'):
        for r in rows('calibration/dsp08/'+name+'.csv'):
            key = f"{name}_{int(r['program'])}_{r['wheel']}"
            original[key] = float(r['rms_db'])
    for r in rows('calibration/dsp09/compare.csv'):
        original[r['id']+'_'+r['wheel']] = float(r['rms_after'])
    for r in rows('calibration/dsp11/changes.csv'):
        if r['test'] in ('0', '1'):
            original[r['id']+'_'+r['test']] = float(r['rms_b'])
    assert original.keys() == data[0].keys()
    errors = [abs(data[0][k][1]-v) for k, v in original.items()]
    print('DSP08/09/11 max error', max(errors))
    assert max(errors) < .002
    for r in rows('calibration/dsp12/comparison.csv'):
        k = r['id']+'_'+r['wheel']
        assert abs(data[0][k][1]-float(r['rms_db'])) < .002
        assert abs(data[2][k][1]-data[0][k][1]-float(r['delta_hp_curve'])) < .002


def report(data):
    for name in ('factory', 'omom'):
        with (out/(name+'.csv')).open('w') as f:
            w = csv.writer(f, lineterminator='\n')
            w.writerow(['id', 'wheel', 'name'] + [c+'_'+m for c in curves
                        for m in ('rms', 'bass', 'protected_frames', 'pre_peak')])
            for key in sorted(data[0]):
                if key.startswith(name+'_'):
                    assert len({d[key][0] for d in data}) == 1
                    w.writerow([*key.rsplit('_', 1), data[0][key][0],
                                *[round(v, 6) for d in data for v in d[key][1:]]])
    values = np.array([[d[k][1:] for k in data[0]] for d in data])
    a, b = values[0, :, :2].T
    quiet = a < -60
    for c, (rms, bass, guard, peak) in zip(curves, values.transpose(0, 2, 1)):
        print(c, 'quiet, rescued, new, gain>=10 quiet, loss>=3 bass above -60,',
              'abs>=3 outside quiet, protection, peak')
        print(sum(rms < -60), sum(quiet & (rms >= -60)), sum(~quiet & (rms < -60)),
              sum(quiet & (rms-a >= 10)), sum((b > -60) & (bass-b <= -3)),
              sum(~quiet & (abs(rms-a) >= 3)), sum(guard > 0), peak.max())


def listen():
    clips = []
    for key in ('factory_482_0', 'omom_214_0', 'factory_24_1'):
        for c in curves:
            x = raw(root/c/(key+'.raw'))
            x[-480:] *= np.linspace(1, 0, 480)[:, None]
            clips.extend([x/np.sqrt(np.mean(x*x)), np.zeros((24000, 2))])
    x = np.concatenate(clips[:-1])
    wavfile.write(demo, rate, np.rint(x*(29000/abs(x).max())).astype('<i2'))


if __name__ == '__main__':
    sweep()
    if Path("reference_private/online").is_dir():
        references()
    else:
        print("Private recordings unavailable, skipping reference comparison")
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(3) as pool:
        data = list(pool.map(bank, curves))
    verify(data)
    report(data)
    listen()
