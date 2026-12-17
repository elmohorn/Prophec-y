"""Consistency checks using published metrics, without the private audio."""
from son01_rank import ROOT, summary,read
from son01_identity import CAL, json
from compare_online_suite import DISPUTED

def test_identity():
    inventory=read(ROOT/'inventory.csv')
    assert len(inventory)==len({r['case'] for r in inventory})==17
    assert {r['case'] for r in inventory if r['audio']=='1'}==DISPUTED|{'RA000'}
    rows=read(ROOT/'scores.csv')
    all_rows=rows+read(ROOT/'octaves.csv')
    assert len(all_rows)==540
    reserved={int(r['program']) for r in json.loads((CAL/'filter_depth_holdout_v019.json').read_text())['programs']}
    assert not reserved.intersection(int(r['program']) for r in all_rows)
    assert [{k:str(v) for k,v in r.items()} for r in summary(all_rows)]==read(ROOT/'ranking.csv')
    for orig in read(CAL/'son01/son.csv'):
        found=[r for r in rows if r['case']==orig['case_id']
               and int(r['program'])==int(r['case'][2:]) and float(r['pre'])==float(orig['pre_roll_s'])]
        assert len(found)==1
        for metric in ('mr_log_spectral_mae_db','log_band_shape_rmse_db','envelope_mae'):
            assert abs(float(found[0][metric])-float(orig[metric]))<1e-6

if __name__=='__main__':
    test_identity()
    print('SON-01 identity checks passed')
