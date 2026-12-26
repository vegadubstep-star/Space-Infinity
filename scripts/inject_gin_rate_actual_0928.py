"""Separate *diagnostic* 1/2/4x actual Gin new-source rate feasibility.
Apply AFTER the scoped prefix injection. Only the explicit Gin diagnostic
source can enter the newly permitted rates. No default rate/legacy state,
production routing, tap/tail shedding, or installer change.
"""
from pathlib import Path
import sys
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
def processor(s):
    return once(s,'diagnosticGinSource!=0&&diagnosticGinBank&&renderOversampling==4&&',
        'diagnosticGinSource!=0&&diagnosticGinBank&&(renderOversampling==1||renderOversampling==2||renderOversampling==4)&&')
def test(s):
    s=once(s,'if(mode!=63&&mode!=71&&mode!=79&&mode!=87)', 'if(mode!=71&&mode!=95&&mode!=103)')
    s=once(s,'    const bool tables=(mode&1)!=0, dependencies=(mode&2)!=0;',
        '''    const bool tables=(mode&1)!=0, dependencies=(mode&2)!=0;
    const int factor=mode==103?1:mode==95?2:4;
    if(count)throw std::runtime_error("rate timing passes only");''')
    s=once(s,'p->useRateArchitectureForTesting(4);','p->useRateArchitectureForTesting(factor);')
    s=once(s,'p->useGinSourceForTesting(mode==63?7:mode==71?8:mode==79?9:10);','p->useGinSourceForTesting(8);')
    s=once(s,'if(p->rateArchitectureForTesting()!=4)','if(p->rateArchitectureForTesting()!=factor)')
    # Every arm renders same MIDI events, all 16 tap voices, full sound and FX.
    # Extend render beyond the final note-off; do not claim complete tails if
    # actual remaining active count/energy disproves it.
    s=once(s,'const int frames=int(3.2*c.rate)','const int frames=int(6.4*c.rate)')
    s=once(s,'struct Row{int frame,midi,active,released;double ms;};','struct Row{int frame,midi,active,released;double ms;int latency;};')
    s=once(s,'trace.push_back({i,events,counts[0],counts[1],ms});',
        'trace.push_back({i,events,counts[0],counts[1],ms,p->getLatencySamples()});')
    s=once(s,'index,midi_events,active,released,milliseconds,deadline_ms\\n',
        'index,midi_events,active,released,milliseconds,deadline_ms,latency_samples\\n')
    s=once(s,"<<r.ms<<','<<deadline<<'\\n';","<<r.ms<<','<<deadline<<','<<r.latency<<'\\n';")
    s=once(s,'gin_profile_group_ages\\n','gin_profile_group_ages,render_factor,final_active,final_released\\n')
    s=once(s,"for(auto x:gin)sum<<','<<x;sum<<'\\n';sum.flush();",
        "for(auto x:gin)sum<<','<<x;sum<<','<<factor<<','<<trace.back().active<<','<<trace.back().released<<'\\n';sum.flush();")
    s=once(s,'<<" 4x "<<c.rate','<<" "<<factor<<"x "<<c.rate')
    return s
if __name__=='__main__':
    root=Path(sys.argv[1]) if len(sys.argv)>1 else Path('native-vst3')
    p=root/'Source/PluginProcessor.cpp';p.write_text(processor(p.read_text()))
    p=root/'Tests/PadStackQuick0928.h';p.write_text(test(p.read_text()))
    print('Injected explicit non-distributable new-source rate feasibility; production/legacy rate unchanged')
