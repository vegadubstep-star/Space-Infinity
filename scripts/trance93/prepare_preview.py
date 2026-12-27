"""Test-only native preview changes, run after the previously verified harness cache preparation.
The production processor and plugin remain exactly pinned; only the SoundAudit main changes.
"""
from pathlib import Path
import hashlib,json,os
p=Path('native-vst3/Tests/SoundQualityAudit.cpp')
s=p.read_text()
old='entry.category=="Pads"&&signature==0.f'
assert s.count(old)==1;s=s.replace(old,'signature==0.f')
s=s.replace('intentional clean direct-Gin Pad not active','intentional clean direct-Gin factory voice not active')
# Additional group uses original performance patterns and identical dry/wet endpoint tests.
pos=s.index('   if(group.startsWith("collection-design-")){')
block=r'''
   if(group=="collection-trance93-preview"){
    const auto restore=[&]{p->setStateInformation(state.getData(),int(state.getSize()));};
    const bool acid=entry.category=="Acid",low=entry.category=="Bass"||acid,arp=entry.category=="Arps & Sequences",stab=entry.category=="Stabs";
    const bool hard=entry.name=="Blade Avenue"||entry.name=="Rhine Voltage"||entry.name=="Afterburner Signal"||entry.name=="Fast Forward"||entry.name=="Corrosive Current"||entry.name=="Chrome Siren"||entry.name=="Ion Striker"||entry.name=="Warehouse Motor";
    const double bpm=hard||acid||stab?165.:138.,beat=60./bpm;
    struct Clock final:juce::AudioPlayHead{double bpm=138.,t=0.;juce::Optional<PositionInfo> getPosition()const override{PositionInfo pos;pos.setBpm(bpm);pos.setPpqPosition(t*bpm/60.);pos.setIsPlaying(true);return pos;}} clock;
    clock.bpm=bpm;p->setPlayHead(&clock);
    const int k=low?40:60;const double duration=7.5;
    std::vector<std::pair<double,juce::MidiMessage>> ev;
    auto note=[&](int n,double b,double len,int vel){ev.push_back({b*beat,juce::MidiMessage::noteOn(1,n,juce::uint8(vel))});ev.push_back({(b+len)*beat,juce::MidiMessage::noteOff(1,n)});};
    // Original short-note patterns with an extended held note to expose OPEN behaviour.
    if(low){
     const bool offbeat=entry.name=="Kick Pocket"||entry.name=="Backroom Pressure"||entry.name=="Cyclone Block"||entry.name=="Pressure Buffer";
     const int roots[]{0,0,-2,-2,-5,-5,-3,-3};
     const int roll[]{0,0,7,0,0,12,0,5};
     for(int b=0;b<8;++b){if(offbeat)note(k+roots[b],b+.5,.42,111);
      else for(int i=0;i<4;++i)if(i||b%2)note(k+roots[b]+roll[(b*4+i)%8],b+i*.25,.18,i==1?117:95);}
    }else if(arp){for(int n:{0,3,7,12})note(k+n,0,4,110);for(int n:{-2,2,5,10})note(k+n,4,4,104);}
    else if(stab){for(int hit=0;hit<8;++hit)for(int n:{0,3,7})note(k+n+(hit>=4?-2:0),hit+.5,.22,104+(hit%3)*6);}
    else {
     const int notes[]{0,5,7,12,3,10,7,2,5,12,10,7,3,5,2,0,7,10,12,15,10,7,5,3,2,9,7,5,3,2,0,7};
     for(int i=0;i<24;++i)note(k+notes[i],i*.25,i%8==3?.235:.175,96+(i%4==0?15:0));
     note(k+7,6,1.4,111);note(k+12,7.5,.45,103);
    }
    std::stable_sort(ev.begin(),ev.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    auto* m=new juce::DynamicObject;m->setProperty("key",entry.key);m->setProperty("category",entry.category);m->setProperty("bpm",bpm);
    const auto dir=out.getChildFile("Audio");dir.createDirectory();juce::StringArray errors;
    const auto stem=juce::String(id)+"_"+entry.name.replaceCharacter('/','_');
    for(int mode=0;mode<4;++mode){
     restore();const bool dry=mode>=2,open=(mode%2)==1;
     if(dry){dryEffects(*p);if(arp)put(*p,"tranceArpEnabled",1);}
     put(*p,"freeMacro0",open?1.f:0.f);clock.t=0.;
     measureCallback=true;auto a=render(*p,48000,512,duration,{},-1,[&](double t){clock.t=t;},ev);
     auto v=metrics(a);v.getDynamicObject()->setProperty("render_seconds",duration);v.getDynamicObject()->setProperty("max_callback_ms",a.maxCallback*1000.);
     v.getDynamicObject()->setProperty("active_rms",rms(a,beat*2.,beat*7.8));v.getDynamicObject()->setProperty("tail_rms",rms(a,duration-.5,duration));
     const auto label=juce::String(dry?"dry":"wet")+"_"+(open?"open":"closed");m->setProperty(label,v);
     for(const auto& e:safety(v))errors.add(label+": "+e);
     wav(dir.getChildFile(stem+"_"+label+".wav"),a);
    }
    measureCallback=false;p->setPlayHead(nullptr);report.add(id,"native trance93 macro endpoint and performance",entry.name,juce::var(m),errors);continue;
   }
'''
s=s[:pos]+block+s[pos:];p.write_text(s)
a=Path('release/audit/PAD_HARNESS_CACHE_REUSE.json')
r=json.loads(a.read_text());r['test_patched_sha256']=hashlib.sha256(p.read_bytes()).hexdigest();r['trance93_test_only']=True;a.write_text(json.dumps(r,indent=2)+'\n')
