import csv,gzip,shutil,pathlib,subprocess,sys
root=pathlib.Path(__file__).parent
base=pathlib.Path('work-fiftieth/evidence/full/native-edge-quality/warp-source-packet-capture')
fields='suite,scenario,block,window,tile,packets,records,wraps,splits,backwards,scheduled,fallback,phase_error,relative_rms_db,max_error,actual_comparisons,actual_max_error,actual_relative_rms_db,base_p50_ms,candidate_p50_ms,base_p95_ms,candidate_p95_ms,base_max_ms,candidate_max_ms'.split(',')
for exe in sys.argv[1:]:
 with (root/(exe+'-actual.csv')).open('w',newline='') as f:
  w=csv.writer(f);w.writerow(fields)
  for p in sorted(base.glob('*/*.gz')):
   with gzip.open(p,'rb') as a,(root/'raw.bin').open('wb') as out:shutil.copyfileobj(a,out)
   x=subprocess.check_output([str(root/exe),str(root/'raw.bin')],text=True)
   for line in x.splitlines():w.writerow([p.parent.name.split('-')[1],p.name.split('-')[-1].split('.')[0]]+line.split(','))
   f.flush()
   print(exe,p.parent.name,p.name,flush=True)
 (root/'raw.bin').unlink()
