#pragma once
#include <JuceHeader.h>
namespace presetsearch {
inline juce::String normalise(juce::String text){return text.toLowerCase().replaceCharacters("_-./", "    ");}
inline juce::String cleanTags(const juce::String& text){auto all=juce::StringArray::fromTokens(text,",;","");juce::StringArray unique;for(auto tag:all){tag=tag.trim();if(tag.isNotEmpty()&&!unique.contains(tag,true))unique.add(tag);}return unique.joinIntoString(",");}
inline bool matchesEntry(const juce::String& name,const juce::String& category,const juce::String& creator,const juce::String& tags,const juce::String& query){
    const auto all=normalise(name+" "+category+" "+creator+" "+tags);auto alternatives=juce::StringArray::fromTokens(query,"|","\"");if(alternatives.isEmpty())return true;
    for(const auto& clause:alternatives){auto terms=juce::StringArray::fromTokens(clause," \t\r\n","\"");bool matched=true,hasTerm=false;
        for(auto term:terms){term=term.trim();const bool exclude=term.startsWithChar('-');if(exclude)term=term.substring(1);juce::String hay=all;const int colon=term.indexOfChar(':');if(colon>0){const auto field=term.substring(0,colon).toLowerCase();bool known=true;if(field=="name")hay=normalise(name);else if(field=="type"||field=="category")hay=normalise(category);else if(field=="creator"||field=="author")hay=normalise(creator);else if(field=="tag"||field=="tags")hay=normalise(tags);else known=false;if(known)term=term.substring(colon+1);}term=normalise(term.unquoted());if(term.isEmpty())continue;hasTerm=true;if(hay.contains(term)==exclude){matched=false;break;}}
        if(matched&&hasTerm)return true;
    }
    return query.trim().isEmpty();
}
inline bool matches(const juce::String& haystack,const juce::String& query){return matchesEntry(haystack,{},{},{},query);}
}
