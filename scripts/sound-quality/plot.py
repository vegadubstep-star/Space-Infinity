"""Export measurement figures; no subjective sound-quality scores."""
import argparse,json
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
p=argparse.ArgumentParser();p.add_argument('root',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
before={r['id']:r for r in json.loads((a.root/'Baseline/matrix_1.json').read_text())};after={r['id']:r for r in json.loads((a.root/'Final/matrix_1.json').read_text())}
plt.style.use('dark_background');fig,axes=plt.subplots(1,2,figsize=(11,4.1),layout='constrained');fig.patch.set_facecolor('#171b20')
for ax in axes:ax.set_facecolor('#171b20');ax.grid(alpha=.15)
freq=[30,50,100,1000,8000]
for data,label,colour in [(before,'Previous read path','#eb8f83'),(after,'Refined fidelity path','#76ceff')]:
 values=[max(r['metrics']['max_source_error_db'] for r in data.values() if r['group']=='sampler fidelity' and r['metrics']['source_hz']==f) for f in freq];axes[0].semilogx(freq,values,'o-',color=colour,label=label)
axes[0].set(title='Known-WAV frequency balance',xlabel='Source frequency (Hz)',ylabel='Worst absolute level error (dB)');axes[0].legend(fontsize=8);axes[0].set_xticks(freq,[str(f) for f in freq])
for data,label,colour,offset in [(before,'Previous loop','#eb8f83',-.16),(after,'Refined loop','#76ceff',.16)]:
 levels=[20*np.log10(data[i]['metrics']['fundamental']/.12) for i in [174,176]];axes[1].bar(np.arange(2)+offset,levels,width=.3,color=colour,label=label)
 if label=='Refined loop':
  axes[1].plot(np.arange(2)+offset,levels,'D',color=colour,ms=5)
  for x,y in zip(np.arange(2)+offset,levels):axes[1].annotate('≈0 dB',(x,y),xytext=(0,7),textcoords='offset points',ha='center',color=colour,fontsize=8)
axes[1].set(title='Periodic bass loop at raised octaves',ylabel='Fundamental relative to source (dB)');axes[1].set_xticks([0,1],['+1 octave, loop on','+2 octaves, loop on']);axes[1].set_ylim(-14,1);axes[1].axhline(0,color='white',alpha=.3,lw=.8);axes[1].legend(fontsize=8)
fig.suptitle('Infinity — measured sampler improvements',fontsize=14)
fig.savefig(a.output/'Sampler-Measurements.png',dpi=170);fig.savefig(a.output/'Sampler-Measurements.svg');plt.close(fig)

svg=a.output/'Sampler-Measurements.svg';svg.write_text('\n'.join(line.rstrip() for line in svg.read_text().splitlines())+'\n')
