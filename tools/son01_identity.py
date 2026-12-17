"""Rank local alternatives for disputed labels. Never tune on these rankings."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from compare_online_suite import SR, compare, decode

CAL=Path('calibration')
PRE=(0,.5,1.5,3)

def read(p):
    with p.open() as f:
        return list(csv.DictReader(f))

def write(p,rows):
    with p.open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)

def unpack(msg):
    data=msg[6:-1]
    return bytes(v|(((data[i]>>j)&1)<<7) for i in range(0,len(data),8)
                 for j,v in enumerate(data[i+1:i+8]))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('renderer',type=Path)
    parser.add_argument('work',type=Path)
    parser.add_argument('results',type=Path)
    parser.add_argument('--octaves', action='store_true')
    args=parser.parse_args()
    for folder in (args.work,args.results):
        folder.mkdir(parents=True,exist_ok=True)
    bank=Path('plugin/assets/presets/sequential_factory.syx').read_bytes()
    hold=json.loads((CAL/'filter_depth_holdout_v019.json').read_text())
    if sha256(bank).hexdigest()!=hold['factory_bank_sha256']:
        raise ValueError('Different factory bank')
    reserved={int(r['program']) for r in hold['programs']}
    def message(n):
        msg=bank[1178*n:1178*(n+1)]
        if len(msg)!=1178 or msg[:4]!=bytes([240,1,45,2]) or msg[4]*100+msg[5]!=n or msg[-1]!=247:
            raise ValueError(n)
        return msg
    def label(n):
        return unpack(message(n))[107:127].decode('ascii').strip()
    hashes=json.loads((CAL/'recovered_asset_hashes_v019.json').read_text())
    cases=read(CAL/'recovered_reference_suite_v019.csv')
    inventory=read(CAL/'reference_a_inventory_v019.csv')
    ids={r['case_id'] for r in inventory}
    out=[]
    for r in inventory+[c for c in cases if c['case_id'] not in ids]:
        n=int(r['program'])
        expected=label(n)
        if expected!=r['name'] and expected.replace('P5 ','Prophet-5 Preset #')!=r['name']:
            raise ValueError((n,expected,r['name']))
        out.append(dict(case=r['case_id'],program=n,bank_name=expected,listed=r['name'],
                        inventory=int(r['case_id'] in ids),audio=int(any(c['case_id']==r['case_id'] for c in cases))))
    write(args.results/'inventory.csv',out)
    jobs=[]
    refs={}
    for c in cases:
        n=int(c['program'])
        key=c['case_id']
        for field in ('events','sysex','reference'):
            p=CAL/c[field]
            if sha256(p.read_bytes()).hexdigest()!=hashes[p.name.removeprefix('RA')]:
                raise ValueError(p)
        if (CAL/c['sysex']).read_bytes()!=message(n) or n in reserved:
            raise ValueError(key)
        refs[key]=decode(CAL/c['reference'])
        offsets=(-12,12) if args.octaves else (0,)
        for shift in offsets:
            events=read(CAL/c['events'])
            for event in events:
                event['midi_note']=int(event['midi_note'])+shift
            write(args.work/f'{key}_{shift}.csv',events)
        candidates=sorted(set(range(500))-reserved,key=lambda j:(abs(j-n),j))[:9]
        for j in candidates:
            (args.work/f'{j}.syx').write_bytes(message(j))
            jobs.extend((c,j,pre,shift) for shift in offsets for pre in PRE)
    def run(job):
        c,j,pre,shift=job
        key=c['case_id']
        ref=refs[key]
        dest=args.work/f'{key}_{j}_{pre}_{shift}.wav'
        subprocess.run([args.renderer.resolve(),args.work/f'{j}.syx',args.work/f'{key}_{shift}.csv',dest,
                        '--oversampling','2','--tail-seconds','2','--pre-roll-seconds',str(pre)],
                       check=True,stdout=subprocess.DEVNULL)
        a=round(float(c['candidate_start_s'])*SR)
        x=decode(dest)[a:a+len(ref)]
        if len(x)!=len(ref): raise ValueError(dest)
        m=compare(ref,x,c['kind'],float(c['expected_f0_hz'] or 0) or None)
        row=dict(case=key,shift=shift,program=j,name=label(j),pre=pre)
        for k in ('mr_log_spectral_mae_db','log_band_shape_rmse_db','envelope_mae',
                  'alignment_lag_s','reference_centroid_hz','candidate_centroid_hz',
                  'reference_side_mid_ratio','candidate_side_mid_ratio','harmonic_rmse_db'):
            row[k]=m.get(k,'')
        return row
    with ThreadPoolExecutor(4) as pool:
        rows=list(pool.map(run,jobs))
    write(args.results/('octaves.csv' if args.octaves else 'scores.csv'),rows)

if __name__=='__main__':
    main()
