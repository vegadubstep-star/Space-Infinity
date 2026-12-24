import csv, pathlib, numpy as np
from fm_event_model import true_roots,reference,db,nonharm,phi
base=pathlib.Path(__file__).parent
out=[]
for row in csv.DictReader((base/'renders.csv').open(),fieldnames=['rate','hz','ratio','beta','factor','scalar_count','packed_count','max_sub_events','overflow','partial_max_difference']):
    rate,hz,ratio,factor=(int(row[k]) for k in ('rate','hz','ratio','factor'));beta=float(row['beta'])
    ev,dc=true_roots(ratio,beta);ref,Hm=reference(rate,hz,ratio,beta,ev,dc)
    y=np.fromfile(base/'raw'/f'{rate}-{hz}-{ratio}-{round(beta*100)}-{factor}.bin',dtype=np.float32).astype(np.float64)
    assert len(y)==rate
    sine=2*beta*(Hm-1)*np.sin(2*np.pi*ratio*hz*np.arange(rate)/rate+phi)
    target=y+sine
    out.append(dict(**row,expected_events=len(ev)*hz,count_exact=(int(row['packed_count'])==len(ev)*hz),reference_error_db=db(np.mean((target-ref)**2)/np.mean(ref*ref)),uncompensated_error_db=db(np.mean((y-ref)**2)/np.mean(ref*ref)),nonharmonic_dbc=nonharm(target,hz)))
with (base/'reference.csv').open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(out[0]));w.writeheader();w.writerows(out)
for factor in (1,2,4,8):
    rows=[r for r in out if int(r['factor'])==factor]
    worst=max(rows,key=lambda r:r['reference_error_db'])
    print(factor,sum(r['count_exact'] for r in rows),worst['reference_error_db'],worst['rate'],worst['hz'],worst['ratio'],worst['beta'])
