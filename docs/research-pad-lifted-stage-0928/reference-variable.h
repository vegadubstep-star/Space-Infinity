namespace par {
constexpr int maxFrames=1024,group=2,groups=notes/group;
static_assert(groups==12);
struct Voice {
    Bank::Phase phase{};
    ActualNote state{};
    AnalogueColour voltage{};
    infinity::postsoa::OwnedBank post{};
};
struct Frame {
    const Control* c;
    PreparedAnalogueSvf filter,second;
    float scan,alpha,fc,signature,blend;
    infinity::MusicalDrive drive;
    AnalogueColourSettings col,voltage;
    infinity::postsoa::Controls post{0,0};
};
struct Context {
    const Fixture& f;
    infinity::SignatureCoefficients sig;
    infinity::MusicalDrive drive;
    AnalogueColourSettings col,voltage;
    bool circuit=true;
    float voltageBlend=.43f;
    infinity::postsoa::Controls post{.25f,.37f};
    infinity::BuiltinFrameRead frames[2];
    int waves[2];
    float signature=.25f;
    double base[notes]{};
    Context(const Fixture& fixture,const Tables& tables,int wa,int wb,float amount):f(fixture),waves{wa,wb}{
        sig.prepare(f.rate);drive.configure(amount,18.f);
        col=AnalogueColourSettings::make(.012f,.015f,.04f,.025f,f.rate);
        voltage=AnalogueColourSettings::voltage(.039f,.022f,.031f,.027f,f.rate,1.3f);
        circuit=wa!=30; voltageBlend=wa==0?0.f:wa==30?.43f:1.f;
        for(int o=0;o<2;++o)if(waves[o]>=4)frames[o]=tables.frame(waves[o]);
        for(int j=0;j<notes;++j)base[j]=std::log2(f.initial[j].pitch*1024.);
    }
};
struct Output {
    Voice states[group]{};
    alignas(32) float pcm[group][maxFrames][2]{};
};
struct Input {
    const Context* ctx=nullptr;
    Voice states[group]{};
    const Frame* frames=nullptr;
    int first=0,start=0,count=0;
};
void render(const Input& in,Output& out) noexcept {
    using namespace infinity;
    const auto& c=*in.ctx;const auto& f=c.f;
    for(int j=0;j<group;++j){
        const auto id=in.first+j;const auto& note=f.initial[id];
        auto v=in.states[j];auto& s=v.state;
        for(int k=0;k<in.count;++k){
            const int n=in.start+k;auto& dest=out.pcm[j][k];
            if(n<note.start){dest[0]=dest[1]=0;continue;}
            const auto& fr=in.frames[k];const auto& p=*fr.c;
            float raw=0,side=0;
            for(int o=0;o<2;++o){
                float m=raw,w=side,gain=(o==0?.58f:.36f)*(0.9f+.1f*fr.scan);
                auto* ph=v.phase.p[o].data();
                if(c.waves[o]>=4){
                    auto frame=c.frames[o];frame.frameMix=fr.scan;
                    renderAdjacentTable16(ph,p.ratio[o].data(),p.log[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,c.base[id],false,frame,gain,1,m,w);
                }else if(c.waves[o]==1)renderPositivePulse16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,1,gain,1,m,w);
                else renderPositiveSaw16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,1,gain,1,m,w);
                m-=raw;w-=side; // Original oscillator B begins with the previous stereo accumulator.
                s.sig.oscillator(o,m,w,fr.signature,16,true,c.sig,note.pitch*f.rate);
                raw+=m;side+=w;
            }
            s.subPhase+=note.pitch*.5;if(s.subPhase>=1)s.subPhase-=1;
            s.sub=float(.012*std::sin(s.subPhase*2*::pi));
            auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            raw+=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
            s.sig.preFilter(raw,side,fr.signature,c.sig);
            if(fr.drive.amount>0){const float l=fr.drive.process(raw+side),r=fr.drive.process(raw-side);raw=.5f*(l+r);side=.5f*(l-r);}
            float m,w;
            if(f.mode==0){
                s.pole[0]+=fr.alpha*(raw*(1+p.resonance*.7f)-s.pole[0]);m=s.pole[0];
                s.pole[1]+=fr.alpha*(side*(1+p.resonance*.7f)-s.pole[1]);w=s.pole[1];
            }else{
                auto y=svfStereoPair(fr.filter,raw,side,s.svf[0],s.svf[1],0);
                if(f.mode==4)y=svfStereoPair(fr.second,y[0],y[1],s.cascade[0],s.cascade[1],0);
                m=y[0];w=y[1];
            }
            s.sig.resonanceBody(m,w,fr.signature,f.mode,p.resonance,fr.fc,c.sig);
            m+=s.sub;
            const float gain=f.env[n][id]*.14f;
            const float vl=m+w,vr=m-w;
            std::array<float,2> colour{vl*gain,vr*gain};
            if(fr.blend<.999999f)colour=colourPair(s.colour,fr.col,colour[0],colour[1]);
            if(fr.blend>.000001f){auto vcol=colourPair(v.voltage,fr.voltage,vl,vr);float cl=vcol[0]*gain,cr=vcol[1]*gain;colour[0]+=fr.blend*(cl-colour[0]);colour[1]+=fr.blend*(cr-colour[1]);}
            infinity::postsoa::scalarOwnedOne(v.post,0,colour[0],colour[1],1-.35f*fr.scan,c.circuit,fr.post,c.sig);
            dest[0]=colour[0];dest[1]=colour[1];
        }
        out.states[j]=v;
    }
}
bool same(const Voice& a,const Voice& b){
    const auto& x=a.state;const auto& y=b.state;
    if(a.phase.p[0]!=b.phase.p[0]||a.phase.p[1]!=b.phase.p[1]||x.noise!=y.noise||x.subPhase!=y.subPhase||x.sub!=y.sub)return false;
    for(int c=0;c<2;++c){
        if(x.pole[c]!=y.pole[c])return false;
        for(int k=0;k<2;++k)if(x.svf[c][k]!=y.svf[c][k]||x.cascade[c][k]!=y.cascade[c][k])return false;
        if(x.colour.memory[c]!=y.colour.memory[c]||x.colour.input[c]!=y.colour.input[c]||x.colour.output[c]!=y.colour.output[c]||x.sig.filterBass[c]!=y.sig.filterBass[c])return false;
        for(int o=0;o<2;++o){
            const auto& p=x.sig.tone[o];const auto& q=y.sig.tone[o];
            if(p.low!=q.low||p.body!=q.body||p.air!=q.air||
               p.profile.lower!=q.profile.lower||p.profile.upper!=q.profile.upper||p.profile.air!=q.profile.air||
               p.profile.bodyGain!=q.profile.bodyGain||p.profile.bassGain!=q.profile.bassGain||p.profile.airLoss!=q.profile.airLoss||
               p.profile.previousFrequency!=q.profile.previousFrequency||p.profile.previousPole!=q.profile.previousPole)return false;
        }
    }
    return x.sig.pre.dc==y.sig.pre.dc&&x.sig.post.dc==y.sig.post.dc&&a.voltage.memory==b.voltage.memory&&a.voltage.input==b.voltage.input&&a.voltage.output==b.voltage.output&&a.post.bass==b.post.bass&&a.post.mud==b.post.mud&&a.post.air==b.post.air&&a.post.dcIn==b.post.dcIn&&a.post.dcOut==b.post.dcOut&&a.post.postDc==b.post.postDc;
}
}
