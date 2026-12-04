#pragma once
#include <JuceHeader.h>
namespace presetsearch {
inline juce::String normalise(juce::String text){
    return text.toLowerCase().replaceCharacters("_-./", "    ");
}
inline bool matches(const juce::String& haystack,const juce::String& query){
    const auto hay=normalise(haystack);
    auto terms=juce::StringArray::fromTokens(query," \t\r\n","\"");
    for(auto term:terms){term=term.trim();const bool exclude=term.startsWithChar('-');if(exclude)term=term.substring(1);term=normalise(term.unquoted());if(term.isEmpty())continue;const bool found=hay.contains(term);if(found==exclude)return false;}
    return true;
}
}
