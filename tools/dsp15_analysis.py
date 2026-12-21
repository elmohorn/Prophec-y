"""DSP-15. Compare identical gestures under filter-only interventions."""
import csv
import sys
from pathlib import Path

import numpy as np
from dsp14_analysis import audio, metrics, read, write

root, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
controls = {r['id']+'_'+r['wheel']: r for bank in ('factory', 'omom')
            for r in read('calibration/dsp14/'+bank+'.csv')}
tests = set(range(64)) | {64, 128, 192, 256, 512, 768}
all_results = {}
for f in sorted(root.glob('*.csv')):
    with f.open() as stream:
        for row in csv.reader(stream):
            key, name, trim, uni, invalid, guard, peak, curve, mask, *stage = row
            c, m = int(curve), int(mask)
            assert int(invalid) == 0 and c in (0, 1) and m in tests
            assert f.stem == key+'_'+curve and controls[key]['name'] == name
            x = audio(root/curve, mask, key)
            rms, bass = metrics(x)
            if not m:
                prefix = 'hybrid' if c else 'stock'
                for label, value in [('rms', rms), ('bass', bass)]:
                    assert abs(value-float(controls[key][prefix+'_'+label])) < .00001
            fields = ['input', 'hp', 'lp', 'cross_pct', 'hp_hz', 'lp_hz']
            assert len(stage) == len(fields) and np.isfinite(list(map(float, stage))).all()
            results = all_results.setdefault(key, {})
            assert (c, m) not in results
            results[c, m] = dict(case=key, hybrid=c, disabled=m,
                                 **dict(zip(fields, (round(float(v), 5) for v in stage))),
                                 rms=round(float(rms), 5), bass=round(float(bass), 5),
                                 protected_frames=int(guard))

assert len(all_results) == 6
summary = []
for key, d in all_results.items():
    assert len(d) == 2*len(tests)
    for c in (0, 1):
        assert len({r['input'] for r in d.values()}) == 1
        for m in (64, 192):
            assert np.array_equal(audio(root/'0', str(m), key), audio(root/'1', str(m), key))
        assert d[c, 64]['input'] == d[c, 64]['hp']
        assert d[c, 128]['hp'] == d[c, 128]['lp']
    write(out/(key+'.csv'), list(d.values()))
    for m in [0, 1, 2, 3, 4, 8, 12, 16, 32, 48, 63, 64, 128, 192, 256, 512, 768]:
        result = dict(case=key, disabled=m)
        for label in ['hp', 'lp', 'rms', 'bass']:
            a, b = (d[c, m][label] for c in (0, 1))
            result[label+'_delta'] = round(b-a, 5)
            if label in ('rms', 'bass'):
                result[label+'_stock_effect'] = round(a-d[0, 0][label], 5)
                result[label+'_hybrid_effect'] = round(b-d[1, 0][label], 5)
        summary.append(result)
write(out/'comparison.csv', summary)
print('Verified', sum(map(len, all_results.values())), 'renders, protected frames',
      sum(r['protected_frames'] for d in all_results.values() for r in d.values()))

# A wheel reversal should disappear when only the two filter LFO sends are removed.
for key in ('factory_280', 'omom_15'):
    for c in ('0', '1'):
        assert np.array_equal(audio(root/c, '48', key+'_1'), audio(root/c, '0', key+'_0'))
        assert not np.array_equal(audio(root/c, '0', key+'_1'), audio(root/c, '0', key+'_0'))


def demo():
    from scipy.io import wavfile
    clips = []
    for key in ('factory_280_0', 'factory_280_1', 'omom_15_0', 'omom_15_1'):
        for c in ('0', '1'):
            x = audio(root/c, '0', key).astype(float)
            x[-480:] *= np.linspace(1, 0, 480)[:, None]
            clips.extend([x/np.sqrt(np.mean(x*x)), np.zeros((24000, 2))])
    x = np.concatenate(clips[:-1])
    wavfile.write(root/'Prophec-Y-DSP15-LFO-AB.wav', 48000,
                  np.rint(x*(29000/abs(x).max())).astype('<i2'))


demo()
