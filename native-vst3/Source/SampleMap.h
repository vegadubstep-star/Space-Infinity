#pragma once
#include <JuceHeader.h>
#include <map>
#include <regex>
#include <vector>

namespace infinity::samplemap {
// A deliberately bounded SFZ mapping reader. Unsupported opcodes are errors:
// silently dropping a keyswitch, filter or envelope changes the instrument.
struct Region {
    juce::String sample;
    int asset=0,low=0,high=127,velLow=1,velHigh=127,root=60;
    int offset=0,end=-1,loopStart=0,loopEnd=-1,loop=0;
    double tune=0,volume=0,pan=0,release=-1;
};
inline int select(const std::vector<Region>& regions,int note,float velocity) noexcept {
    const int vel=juce::jlimit(1,127,int(std::lround(velocity*127)));
    int best=-1,distance=1000;
    for(size_t i=0;i<regions.size();++i){const auto& r=regions[i];
        if(note<r.low||note>r.high||vel<r.velLow||vel>r.velHigh)continue;
        const int d=std::abs(note-r.root);if(d<distance){best=int(i);distance=d;}}
    return best;
}
inline bool integer(const juce::String& text,int& value){
    const auto s=text.toStdString();char* end=nullptr;const auto n=std::strtoll(s.c_str(),&end,10);
    if(s.empty()||end==s.c_str()||*end||n < -2147483647LL || n>2147483647LL)return false;
    value=int(n);return true;
}
inline bool number(const juce::String& text,double& value){
    const auto s=text.toStdString();char* end=nullptr;value=std::strtod(s.c_str(),&end);
    return end!=s.c_str()&&*end==0&&std::isfinite(value);
}
inline bool note(const juce::String& text,int& value){
    if(integer(text,value))return value>=0&&value<=127;
    const auto s=text.toLowerCase();if(s.length()<2)return false;
    const auto pos=juce::String("c d ef g a b").indexOfChar(s[0]);if(pos<0||s[0]==' ')return false;
    int at=1,acc=0;if(s[at]=='#'){acc=1;++at;}else if(s[at]=='b'){acc=-1;++at;}
    int octave=0;if(!integer(s.substring(at),octave)||octave < -1||octave>9)return false;
    value=(octave+1)*12+pos+acc;return value>=0&&value<=127;
}
inline juce::Result parse(const juce::String& text,std::vector<Region>& output){
    if(text.length()>1024*1024)return juce::Result::fail("SFZ map exceeds 1 MB.");
    std::map<juce::String,juce::String> global,group,current;
    juce::String scope,defaultPath;std::vector<Region> parsed;
    auto finish=[&]()->juce::Result {
        if(scope!="region")return juce::Result::ok();
        Region r;double transpose=0;
        for(const auto& entry:current){const auto& k=entry.first;const auto& v=entry.second;
            int* i=nullptr;double* d=nullptr;bool isNote=false;
            if(k=="sample"){r.sample=defaultPath+v.unquoted();continue;}
            if(k=="key"){int key=0;if(!note(v,key))return juce::Result::fail("Invalid SFZ key: "+v);r.low=r.high=r.root=key;continue;}
            if(k=="lokey"){i=&r.low;isNote=true;}else if(k=="hikey"){i=&r.high;isNote=true;}
            else if(k=="pitch_keycenter"){i=&r.root;isNote=true;}
            else if(k=="lovel")i=&r.velLow;else if(k=="hivel")i=&r.velHigh;
            else if(k=="offset")i=&r.offset;else if(k=="end")i=&r.end;
            else if(k=="loop_start")i=&r.loopStart;else if(k=="loop_end")i=&r.loopEnd;
            else if(k=="tune")d=&r.tune;else if(k=="volume")d=&r.volume;else if(k=="pan")d=&r.pan;else if(k=="ampeg_release")d=&r.release;
            else if(k=="transpose"){int n=0;if(!integer(v,n)||n < -48||n>48)return juce::Result::fail("Invalid SFZ transpose.");transpose=n*100.;continue;}
            else if(k=="loop_mode"){
                if(v=="no_loop")r.loop=0;else if(v=="loop_continuous")r.loop=1;else if(v=="loop_sustain")r.loop=2;
                else return juce::Result::fail("Unsupported SFZ loop_mode: "+v);
                continue;
            }else return juce::Result::fail("Unsupported SFZ opcode: "+k);
            if(i&&!(isNote?note(v,*i):integer(v,*i)))return juce::Result::fail("Invalid SFZ "+k+": "+v);
            if(d&&!number(v,*d))return juce::Result::fail("Invalid SFZ "+k+": "+v);
        }
        r.tune+=transpose;
        if(r.sample.isEmpty()||r.low>r.high||r.low<0||r.high>127||r.velLow<0||r.velHigh>127||r.velLow>r.velHigh
            ||r.offset<0||r.end < -1||r.loopStart<0||r.loopEnd < -1||std::abs(r.tune)>4800||r.volume < -96||r.volume>12||std::abs(r.pan)>100||r.release < -1||r.release>3)
            return juce::Result::fail("Invalid SFZ region range, tuning or gain.");
        // Resolve key shorthand before explicit key overrides (SFZ inheritance).
        if(current.count("lokey")&&!note(current.at("lokey"),r.low))return juce::Result::fail("Invalid lokey.");
        if(current.count("hikey")&&!note(current.at("hikey"),r.high))return juce::Result::fail("Invalid hikey.");
        if(current.count("pitch_keycenter")&&!note(current.at("pitch_keycenter"),r.root))return juce::Result::fail("Invalid pitch_keycenter.");
        if(r.low>r.high)return juce::Result::fail("Invalid SFZ key range.");
        parsed.push_back(r);if(parsed.size()>256)return juce::Result::fail("SFZ maps support up to 256 regions.");
        return juce::Result::ok();
    };
    // Strip line comments while retaining spaces in sample filenames.
    juce::String clean;for(const auto& line:juce::StringArray::fromLines(text)){
        if(line.trimStart().startsWithChar('#'))return juce::Result::fail("SFZ preprocessor directives are not supported.");
        clean+=line.upToFirstOccurrenceOf("//",false,false)+"\n";}
    const auto s=clean.toStdString();
    const std::regex token(R"(<([^>]+)>|([A-Za-z_][A-Za-z_0-9]*)\s*=)");
    std::vector<std::smatch> tokens;for(auto it=std::sregex_iterator(s.begin(),s.end(),token);it!=std::sregex_iterator();++it)tokens.push_back(*it);
    if(tokens.empty()||juce::String(s.substr(0,size_t(tokens[0].position()))).trim().isNotEmpty())return juce::Result::fail("Invalid SFZ header.");
    for(size_t n=0;n<tokens.size();++n){const auto& t=tokens[n];const size_t begin=size_t(t.position()+t.length()),end=n+1<tokens.size()?size_t(tokens[n+1].position()):s.size();
        const auto value=juce::String(s.substr(begin,end-begin)).trim();
        if(t[1].matched){auto result=finish();if(result.failed())return result;scope=juce::String(t[1].str()).trim().toLowerCase();
            if(value.isNotEmpty())return juce::Result::fail("Unexpected text after SFZ header.");
            if(scope=="global"){global.clear();group.clear();current.clear();}
            else if(scope=="group"){group=global;current=group;}
            else if(scope=="region")current=group.empty()?global:group;
            else if(scope!="control")return juce::Result::fail("Unsupported SFZ section: "+scope);
        }else{const auto key=juce::String(t[2].str()).toLowerCase();
            if(scope=="control"){if(key!="default_path")return juce::Result::fail("Unsupported SFZ control: "+key);defaultPath=value.unquoted().replaceCharacter('\\','/');if(defaultPath.isNotEmpty()&&!defaultPath.endsWithChar('/'))defaultPath+='/';}
            else if(scope=="global"){global[key]=value;current=global;}
            else if(scope=="group"){group[key]=value;current=group;}
            else if(scope=="region")current[key]=value;
            else return juce::Result::fail("SFZ opcode outside a section.");
        }
    }
    auto result=finish();if(result.failed())return result;
    if(parsed.empty())return juce::Result::fail("SFZ has no sample regions.");
    output=std::move(parsed);return juce::Result::ok();
}
}
