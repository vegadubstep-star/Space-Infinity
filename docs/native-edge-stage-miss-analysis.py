import csv,glob,statistics as s,pathlib,sys,collections
root=pathlib.Path(sys.argv[1])
stages=('host_total_ns','render_setup_ns','sample_loop_ns','render_after_ns','thread_cycles')
out=[]
for passdir in sorted(root.glob('pass*-mode1')):
 for f in sorted(passdir.glob('stage-callback-trace-*.csv')):
  rows=list(csv.DictReader(f.open()))
  groups=collections.defaultdict(list)
  def key(r):return (r['active'],r['released'],r['midi_events'])
  for r in rows:groups[key(r)].append(r)
  for r in rows:
   if float(r['wall_ms'])<=float(r['deadline_ms']):continue
   peers=groups[key(r)]
   med={k:s.median(float(x[k]) for x in peers) for k in stages}
   vals={k:float(r[k]) for k in stages}
   delta={k:vals[k]-med[k] for k in stages}
   d={'pass':passdir.name,'case':f.stem.removeprefix('stage-callback-trace-'),'index':r['index'],'active':r['active'],'released':r['released'],'midi_events':r['midi_events'],'wall_ms':r['wall_ms'],'deadline_ms':r['deadline_ms'],'peer_count':len(peers)}
   for k in stages:d[k]=vals[k];d['peer_'+k]=med[k];d['delta_'+k]=delta[k]
   d['loop_fraction_of_host_excess']=delta['sample_loop_ns']/delta['host_total_ns'] if delta['host_total_ns']>0 else ''
   out.append(d)
with open(sys.argv[2],'w') as f:
 w=csv.DictWriter(f,fieldnames=out[0]);w.writeheader();w.writerows(out)
print('misses',len(out),'peer counts',s.median(r['peer_count'] for r in out),'host excess',s.median(r['delta_host_total_ns'] for r in out)/1e6,'loop excess',s.median(r['delta_sample_loop_ns'] for r in out)/1e6)
for r in out:print(r['pass'],r['case'],r['index'],r['active'],r['released'],r['wall_ms'],r['deadline_ms'],round(r['delta_host_total_ns']/1e6,3),round(r['delta_sample_loop_ns']/1e6,3),r['loop_fraction_of_host_excess'],round(r['thread_cycles']/r['peer_thread_cycles'],2))
