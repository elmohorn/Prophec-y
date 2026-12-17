"""Build a private offline A/B player from verified Reference A and pre-roll 0."""
import base64
import csv
import hashlib
import io
import json
from pathlib import Path
import sys
import wave

import numpy as np
from compare_online_suite import SR, aligned_pair, decode, rms

def wav(x):
    buf = io.BytesIO()
    with wave.open(buf, 'wb') as f:
        f.setparams((2, 2, SR, 0, 'NONE', 'PCM'))
        f.writeframes(np.rint(x * 32767).astype('<i2').tobytes())
    return 'data:audio/wav;base64,' + base64.b64encode(buf.getvalue()).decode()

def build(run, target):
    manifest = Path('calibration/recovered_reference_suite_v019.csv')
    hashes = json.loads(Path('calibration/recovered_asset_hashes_v019.json').read_text())
    pairs = []
    for case in csv.DictReader(manifest.open()):
        if case['case_id']=='RA024':
            continue  # See SON-01-RA024. Only the dedicated player tests this attribution.
        for key in ('events','reference','sysex'):
            path = manifest.parent / case[key]
            if hashlib.sha256(path.read_bytes()).hexdigest() != hashes[path.name.removeprefix('RA')]:
                raise ValueError(f'Unexpected input {path}')
        ref = decode(manifest.parent / case['reference'])
        start = round(float(case['candidate_start_s']) * SR)
        eng = decode(run / 'renders/current' / (case['case_id'] + '_pre0.wav'))[start:start+len(ref)]
        if len(eng) != len(ref):
            raise ValueError('Short render')
        if case['kind'] == 'performance':
            ref, eng, _ = aligned_pair(ref, eng)
        audio = np.stack([ref, eng])
        fade = np.linspace(0, 1, 240)[None,:,None]
        audio[:,:240] *= fade
        audio[:,-240:] *= fade[:,::-1]
        for clip in audio:
            clip /= rms(clip)
        audio *= min(.1, .88 / np.max(np.abs(audio)))
        if not np.isfinite(audio).all() or abs(20*np.log10(rms(audio[0])/rms(audio[1]))) > .01:
            raise ValueError('Invalid levels')
        pairs.append([case['program'].zfill(3), case['name'], case['trust'], *map(wav, audio)])
    template = Path(__file__).with_name('son01_player.html').read_text()
    if len(sys.argv) == 4:
        fonts = Path(sys.argv[3])
        font = base64.b64encode((fonts/'Inter_400Regular.ttf').read_bytes()).decode()
        license_text = (fonts/'OFL.txt').read_text()
        css = '@font-face{font-family:Inter;src:url(data:font/ttf;base64,'+font+')}'
        template = template.replace('<style>', '<!--'+license_text+'--><style>'+css)
    target.write_text(template.replace('/*PAIRS*/[]',json.dumps(pairs)))

if __name__ == '__main__':
    build(Path(sys.argv[1]), Path(sys.argv[2]))
