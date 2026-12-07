"""Select 32 complementary root-relative motifs from the user's MIDI examples.

The existing editor is 16 steps. Extract complete one/two-bar rhythmic cells,
retain rests, gates and accents, and avoid collapsing polyphonic hits into
arbitrary running-status events. This does not change saved custom phrases.
"""
from pathlib import Path
import argparse, collections, json, math
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
SCALES={'Minor':[0,2,3,5,7,8,10],'Major':[0,2,4,5,7,9,11],'Dorian':[0,2,3,5,7,9,10],'Phrygian':[0,1,3,5,7,8,10]}

def candidates(source):
    notes=source['notes'];hist=collections.Counter()
    for note in notes:hist[note['note']%12]+=min(1,note['duration'])*note['velocity']
    # Score scale fit and tonic support across the full phrase, then transpose
    # the selected motif by that root. All pitch intervals remain intact.
    key,mode=max(((key,mode) for key in range(12) for mode in SCALES),key=lambda km:sum(hist[(km[0]+degree)%12] for degree in SCALES[km[1]])+.25*hist[km[0]])
    for division,rate in [(.25,2),(.5,1)]:
        span=division*16
        for begin in np.arange(0,max(span,source['end_beats']-span+1e-6),span):
            rows=[n for n in notes if begin-.02<=n['start']<begin+span-.02]
            if not rows:continue
            anchor=12*round((np.median([n['note'] for n in rows])-key)/12)+key
            pitch=[0]*16;velocity=[0.]*16;gates=[1.]*16;error=0
            for note in rows:
                step=round((note['start']-begin)/division)
                if not 0<=step<16:continue
                error=max(error,abs(note['start']-begin-step*division))
                # A chord's top voice is the melodic arp contour; explicit in
                # provenance so a chord file is never mislabelled lossless.
                if velocity[step] and note['note']<pitch[step]+anchor:continue
                pitch[step]=note['note']-anchor;velocity[step]=note['velocity']/127
                gates[step]=min(3.5,max(.08,note['duration']/division))
            active=[n for n,v in zip(pitch,velocity) if v]
            if len(active)<6 or len(set(active))<3 or error>division*.16 or min(active)<-24 or max(active)>24:continue
            gate=.8;ratios=[round(g/gate,5) for g in gates]
            # Most expressive accents are fairly subtle in these recordings;
            # keep their measured relationships, don't impose a stock mask.
            peak=max(velocity);velocity=[round(v/peak,5) for v in velocity]
            signature=tuple((n-active[0],v>0) for n,v in zip(pitch,velocity))
            yield dict(source=source['name'],begin_beat=float(begin),source_root=key,mode=mode,notes=pitch,velocity=velocity,gates=ratios,rate=rate,gate=gate,scale=SCALES[mode],signature=signature)

def choose(sources,count):
    pool=list(c for s in sources for c in candidates(s));selected=[];seen=set();used=set()
    while pool and len(selected)<count:
        best=None;score=-1
        for c in pool:
            if c['signature'] in seen:continue
            if not selected:distance=len(set(n for n,v in zip(c['notes'],c['velocity']) if v))/16
            else:
                distance=min(sum((a[1]!=b[1])*.55+(a[1] and b[1])*min(12,abs(a[0]-b[0]))/12*.45 for a,b in zip(c['signature'],s['signature']))/16 for s in selected)
            value=distance+.12*(c['source'] not in used)+.04*sum(v==0 for v in c['velocity'])/16
            if value>score:score=value;best=c
        if best is None:break
        selected.append(best);seen.add(best['signature']);used.add(best['source']);pool.remove(best)
    if len(selected)!=count:raise ValueError('Not enough distinct usable MIDI motifs')
    return selected

def main():
    p=argparse.ArgumentParser();p.add_argument('analysis',type=Path);a=p.parse_args();sources=json.loads(a.analysis.read_text())['midi'];selected=choose(sources,32)
    slots=[family*5+variant for family in range(20) for variant in (2,4)][:32]
    names=['Prism Relay','Glass Transit','Nightline','Pulse Terrace','Chrome Horizon','Signal Bloom','Orbit Tension','Arctic Run','Radiant Circuit','Afterlight','Neon Crest','Velvet Motion','Amber Trace','Solar Drift','Future Memory','Crystal Route','Lunar Answer','Skyline Thread','Cobalt Echo','Halo Crossing','Ember Flight','Polar Thread','Midnight Voltage','Mirror Path','Dawn Relay','Silver Orbit','Electric Haze','Prismatic Turn','Northbound','Open Skies','Static Mirage','Gravity Line']
    original=json.loads((ROOT/'docs/trance-arp/AUTHORED-PATTERNS.json').read_text());result=[]
    for slot,name,c in zip(slots,names,selected):
        del c['signature'];result.append(dict(slot=slot,name=name,family=original[slot]['family'],group=original[slot]['group'],influence='User-provided MIDI phrasing',**c))
    (ROOT/'scripts/trance-arp/USER_REFERENCE_PATTERNS.json').write_text(json.dumps(result,indent=2)+'\n')
    print(f'Selected {len(result)} distinct MIDI motifs from {len(set(c["source"] for c in result))} source examples; 68 existing patterns retained')

if __name__=='__main__':main()
