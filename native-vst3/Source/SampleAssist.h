#pragma once
#include <JuceHeader.h>

namespace sampleassist {
struct Suggestion {
    int note=-1;float cents=0,confidence=0,start=0,end=1,fadeMs=20,loopConfidence=0;
    bool loop=false;unsigned revision=0;int source=0;
};
// Non-realtime analysis. Keep the immutable PCM snapshot alive, never the audio lock.
inline Suggestion analyse(const juce::AudioBuffer<float>& audio,double rate,float onset=0){
    Suggestion result;const int count=audio.getNumSamples();if(count<512||rate<=0)return result;
    int channel=0;for(int c=1;c<audio.getNumChannels();++c)if(audio.getRMSLevel(c,0,count)>audio.getRMSLevel(channel,0,count))channel=c;
    const auto* pcm=audio.getReadPointer(channel);const double step=juce::jmax(1.,rate/12000.);const double analysisRate=rate/step;
    std::vector<std::pair<double,double>> pitches;
    for(double position:{.18,.43,.68}){
        constexpr int length=3072;const int begin=juce::jlimit(0,juce::jmax(0,count-int(length*step)-1),int((onset+(1-onset)*position)*count));
        const int n=juce::jmin(length,int((count-begin-1)/step));if(n<512)continue;
        std::vector<double> x(size_t(n),0);double mean=0,power=0;for(int i=0;i<n;++i){const double at=begin+i*step;const int k=int(at);x[size_t(i)]=pcm[k]+(pcm[juce::jmin(k+1,count-1)]-pcm[k])*(at-k);mean+=x[size_t(i)];}mean/=n;for(auto& v:x){v-=mean;power+=v*v;}if(power/n<1.e-8)continue;
        const int minLag=juce::jmax(3,int(analysisRate/2100)),maxLag=juce::jmin(n/3,int(analysisRate/35));std::vector<double> d(size_t(maxLag+1),1);double sum=0;
        for(int lag=1;lag<=maxLag;++lag){double delta=0;for(int i=0;i<n-maxLag;++i){const double v=x[size_t(i)]-x[size_t(i+lag)];delta+=v*v;}sum+=delta;d[size_t(lag)]=sum>1.e-12?delta*lag/sum:1;}
        int best=-1;for(int lag=minLag;lag<maxLag;++lag)if(d[size_t(lag)]<.16){while(lag+1<maxLag&&d[size_t(lag+1)]<d[size_t(lag)])++lag;best=lag;break;}if(best<0)continue;
        const double a=d[size_t(best-1)],b=d[size_t(best)],c=d[size_t(best+1)],den=a-2*b+c;const double lag=best+(std::abs(den)>1.e-10?juce::jlimit(-.5,.5,.5*(a-c)/den):0);
        pitches.emplace_back(69+12*std::log2(analysisRate/lag/440.),1-b);
    }
    if(pitches.size()>=2){std::sort(pitches.begin(),pitches.end());const double midi=pitches[pitches.size()/2].first;double confidence=0;int stable=0;for(auto [pitch,score]:pitches)if(std::abs(pitch-midi)<.18){confidence+=score;++stable;}if(stable>=2&&midi>=24&&midi<=100){result.note=juce::roundToInt(midi);result.cents=float((midi-result.note)*100);result.confidence=float(confidence/stable);}}
    // Match stereo waveform windows and their energy at both ends of a sustained region.
    if(count/rate<.35)return result;
    const int window=juce::jmin(256,count/16),first=juce::jmax(window,int((onset+.1f)*count)),last=count-window-1;if(last-first<rate*.18)return result;
    double best=1.e9;int bestA=0,bestB=0;
    for(int aIndex=0;aIndex<24;++aIndex){const int a=first+int((last-first)*.22*aIndex/23);for(int bIndex=0;bIndex<96;++bIndex){const int b=first+int((last-first)*(.55+.43*bIndex/95));if(b-a<rate*.15)continue;double error=0,ea=0,eb=0;
        for(int c=0;c<audio.getNumChannels();++c){const auto* p=audio.getReadPointer(c);for(int i=0;i<window;i+=4){const double x=p[a+i-window/2],y=p[b+i-window/2];error+=(x-y)*(x-y);ea+=x*x;eb+=y*y;}}
        if(ea<1.e-7||eb<1.e-7||eb/ea<.45||eb/ea>2.2)continue;const double cost=error/(ea+eb)+.025*std::abs(std::log(eb/ea));if(cost<best){best=cost;bestA=a;bestB=b;}
    }}
    if(best<.48){result.loop=true;result.start=float(bestA)/float(count-1);result.end=float(bestB)/float(count-1);result.loopConfidence=float(1-best);result.fadeMs=float(juce::jlimit(5.,35.,(bestB-bestA)/rate*100));}
    return result;
}
}
