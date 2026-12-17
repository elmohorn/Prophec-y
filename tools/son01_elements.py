"""Validate local publisher recordings. Never put source audio into Git."""
import csv
import json
from pathlib import Path
import sys
import numpy as np
from compare_online_suite import decode, SR
from inspect_reference_media import inspect

CAL=Path('calibration')
ROOT=CAL/'son01/elements'
def read(path):
    return json.loads((CAL/path).read_text())

def write(path,rows):
    with (ROOT/path).open('w') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(rows[0]),lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)

def sources():
    previous=read('v019_basic_waves/protocol.json')['media']+read('v019_closeout/hardware_manifest.json')['sources']
    files={r['source_url'].split('/')[-1]:(r['source_url'],r['sha256']) for r in previous}
    for item in read('v019_sync_sources/acquisition.json')['files']:
        files[item['filename']]=(item['url'],item['sha256'])
    for stem in ('Saw-Filter-0-127-164-255','Saw-Filter-0-127-164-255-Res-255','Detune-Unison4'):
        name='OB6-P6-Vergleich-'+stem+'.mp3'
        files[name]=('https://www.amazona.de/wp-content/uploads/2030/01/'+name,None)
    for stem in ('Hi-Pass-Filterfahrt','Low-Pass-Filterfahrt','Distortion-Rise','057-ResoCut-FX',
                 '060-BassSeq-Filtered','501-Percussive-Pad','504-Moroder-Bass','524-BoneBass'):
        name=stem+'.mp3'
        files[name]=('https://www.amazona.de/wp-content/uploads/2015/09/'+name,None)
    return files

def blocks(x):
    for start in range(0,len(x)-SR+1,SR):
        z=x[start:start+SR]
        p=(abs(np.fft.rfft(np.hanning(SR)*z))**2)
        def band(low,high):
            return float(p[low:high].sum())
        db=10*np.log10(max(1e-18,float(np.mean(z*z))))
        if db < -55: continue
        yield dict(start_s=start//SR,rms_dbfs=round(db,3),peak_hz=int(np.argmax(p[20:20000]))+20,
                   upper_share_db=round(10*np.log10(max(band(2000,8000),1e-18)/max(band(40,12000),1e-18)),3))

def main(folder):
    files=sources()
    manifest,features=[],[]
    old=ROOT/'manifest.csv'
    frozen={r['file']:r['sha256'] for r in csv.DictReader(old.open())} if old.exists() else {}
    for path in sorted(folder.iterdir()):
        if path.name not in files: continue
        url,prior=files[path.name]
        info=inspect(path,min_duration=1)
        for expected in (prior,frozen.get(path.name)):
            if expected and info['sha256']!=expected: raise ValueError(path)
        right=path.name.startswith('OB6-')
        if right and info['channels']!=2: raise ValueError(path)
        use='right' if right else 'stereo'
        manifest.append(dict(**info,selection=use,prior_verified=bool(prior),url=url))
        if right and not prior:
            features.extend(dict(file=path.name,**r) for r in blocks(decode(path)[:,1]))
    if len(manifest)!=25 or (frozen and set(frozen)!={r['file'] for r in manifest}):
        raise ValueError('Require the 25 listed files')
    write('manifest.csv',manifest)
    write('right_channel.csv',features)
    print('Checked',len(manifest),'previous',sum(r['prior_verified'] for r in manifest),
          'seconds',sum(r['decoded_duration_s'] for r in manifest))

if __name__=='__main__':
    main(Path(sys.argv[1]))
