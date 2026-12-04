#pragma once
#include <JuceHeader.h>
#include <vector>
#include <array>
namespace presetsearch {
inline juce::String normalise(juce::String text){return text.toLowerCase().replaceCharacters("_-./", "    ");}
inline juce::String cleanTags(const juce::String& text){auto all=juce::StringArray::fromTokens(text,",;","");juce::StringArray unique;for(auto tag:all){tag=tag.trim();if(tag.isNotEmpty()&&!unique.contains(tag,true))unique.add(tag);}return unique.joinIntoString(",");}
class Query {
    struct Term {int field=0;bool exclude=false;juce::String text;};
    std::vector<std::vector<Term>> alternatives;std::array<bool,5> required{};bool empty=false;
public:
    explicit Query(const juce::String& query):empty(query.trim().isEmpty()){
        for(const auto& clause:juce::StringArray::fromTokens(query,"|","\"")){
            std::vector<Term> terms;
            for(auto text:juce::StringArray::fromTokens(clause," \t\r\n","\"")){
                text=text.trim();Term term;term.exclude=text.startsWithChar('-');if(term.exclude)text=text.substring(1);
                const int colon=text.indexOfChar(':');if(colon>0){const auto field=text.substring(0,colon).toLowerCase();
                    if(field=="name")term.field=1;else if(field=="type"||field=="category")term.field=2;else if(field=="creator"||field=="author")term.field=3;else if(field=="tag"||field=="tags")term.field=4;
                    if(term.field)text=text.substring(colon+1);
                }
                term.text=normalise(text.unquoted());if(term.text.isNotEmpty()){required[size_t(term.field)]=true;terms.push_back(std::move(term));}
            }
            if(!terms.empty())alternatives.push_back(std::move(terms));
        }
    }
    bool matchesEntry(const juce::String& name,const juce::String& category,const juce::String& creator,const juce::String& tags)const{
        if(empty)return true;
        std::array<juce::String,5> hay;if(required[0])hay[0]=normalise(name+" "+category+" "+creator+" "+tags);if(required[1])hay[1]=normalise(name);if(required[2])hay[2]=normalise(category);if(required[3])hay[3]=normalise(creator);if(required[4])hay[4]=normalise(tags);
        for(const auto& clause:alternatives){bool matched=true;for(const auto& term:clause)if(hay[size_t(term.field)].contains(term.text)==term.exclude){matched=false;break;}if(matched)return true;}return false;
    }
};
inline bool matchesEntry(const juce::String& name,const juce::String& category,const juce::String& creator,const juce::String& tags,const juce::String& query){return Query(query).matchesEntry(name,category,creator,tags);}
inline bool matches(const juce::String& haystack,const juce::String& query){return matchesEntry(haystack,{},{},{},query);}
}
