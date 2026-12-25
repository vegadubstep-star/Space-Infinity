import csv,gzip,shutil,pathlib,subprocess,sys
root=pathlib.Path(__file__).resolve().parent
base=pathlib.Path(sys.argv[1])
fields='suite,scenario,block,window,wrap,split,back,checks,candidateLanes,phase_error,relative_rms_db,max_error,actual_comparisons,actual_max_error,base_p50_ms,candidate_p50_ms,base_p95_ms,candidate_p95_ms,base_max_ms,candidate_max_ms'.split(',')
with (root/'bank-actual.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow(fields)
 for p in sorted(base.glob('*/*.gz')):
  with gzip.open(p,'rb') as a,(root/'raw.bin').open('wb') as out:shutil.copyfileobj(a,out)
  x=subprocess.check_output([str(root/'bank'),str(root/'raw.bin')],text=True)
  for line in x.splitlines():w.writerow([p.parent.name.split('-')[0],p.name.split('-')[-1].split('.')[0]]+line.split(','))
  f.flush()
  print(p.parent.name,p.name,flush=True)
(root/'raw.bin').unlink()
