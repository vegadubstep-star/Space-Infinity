"""Local prepared integration; apply AFTER actual tail injection.
No production engine selector or project migration. Test-only diagnostics.
All source counts/shape enums remain explicit and unsupported routes stay
on existing fallback with coverage counted; no legacy state is altered.
"""
from pathlib import Path
import sys
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
def processor(s):
    s=once(s,'wave>=0&&wave<=1&&secondWave>=0&&secondWave<=1&&',
             'wave>=0&&wave<infinity::gin0928::shapes&&secondWave>=0&&secondWave<infinity::gin0928::shapes&&')
    s=once(s,'unison1==8&&unison2==8&&\n               scanA==0.f',
             'unison1>=1&&unison1<=8&&unison2>=1&&unison2<=8&&\n               scanA==0.f')
    s=once(s,'stackGeometry[0].total==8&&stackGeometry[1].total==8&&voiceSlot<ginDeferred.size()&&',
             'stackGeometry[0].total==unison1&&stackGeometry[1].total==unison2&&voiceSlot<ginDeferred.size()&&')
    s=once(s,'q.a.count=8;q.a.shape=wave;','q.a.count=unison1;q.a.shape=wave;')
    s=once(s,'q.b.count=8;q.b.shape=secondWave;','q.b.count=unison2;q.b.shape=secondWave;')
    s=once(s,'infinity::gin0928::eight(p,a.phase,raw,rawSide);',
             'if(q.a.count==8)infinity::gin0928::eight(p,a.phase,raw,rawSide);else infinity::gin0928::scalar(p,a.phase,q.a.count,raw,rawSide);')
    s=once(s,'infinity::gin0928::eight(p,b.phase,raw,rawSide);',
             'if(q.b.count==8)infinity::gin0928::eight(p,b.phase,raw,rawSide);else infinity::gin0928::scalar(p,b.phase,q.b.count,raw,rawSide);')
    s=once(s,'diagnosticGinCounts[0]+=2;diagnosticGinCounts[1]+=16;diagnosticGinCounts[2]+=2;',
             'diagnosticGinCounts[0]+=2;diagnosticGinCounts[1]+=uint64_t(q.a.count+q.b.count);diagnosticGinCounts[2]+=2;')
    return s
if __name__=='__main__':
    p=Path(sys.argv[1]);p.write_text(processor(p.read_text()))
