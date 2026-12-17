"""Summarise repeated renders by median. Never count pre-rolls as independent sources."""
from pathlib import Path
from statistics import median
from son01_identity import read,write,PRE

ROOT=Path('calibration/son01/identity')
METRICS=['mr_log_spectral_mae_db','log_band_shape_rmse_db','envelope_mae']

def summary(rows):
    result=[]
    ids=sorted({r['case'] for r in rows})
    for key in ids:
        for shift in (0,-12,12):
            block=[r for r in rows if r['case']==key and int(r['shift'])==shift]
            programs=sorted({int(r['program']) for r in block})
            if len(programs)!=9 or int(key[2:]) not in programs:
                raise ValueError((key,shift))
            table=[]
            for program in programs:
                group=[r for r in block if int(r['program'])==program]
                if sorted(float(r['pre']) for r in group)!=list(PRE):
                    raise ValueError('Incomplete group')
                record=dict(case=key,shift=shift,program=program,name=group[0]['name'])
                for metric in METRICS:
                    record[metric]=median(float(r[metric]) for r in group)
                record['wins']=sum(float(r[METRICS[0]])==min(float(u[METRICS[0]]) for u in block
                                   if u['pre']==r['pre']) for r in group)
                table.append(record)
            for r in table:
                for metric in METRICS:
                    r['rank_'+metric]=1+sum(u[metric]<r[metric] for u in table)
            result.extend(sorted(table,key=lambda r:r[METRICS[0]]))
    return result

if __name__=='__main__':
    write(ROOT/'ranking.csv',summary(read(ROOT/'scores.csv')+read(ROOT/'octaves.csv')))
