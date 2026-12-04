#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <optional>

// Exact-entry syntax is checked before calling legacy display converters.
namespace controltext {
inline juce::String utf8(const char* text){return juce::String::fromUTF8(text);}
struct Number { double value; juce::String unit, normalised; };
inline juce::String normalise(juce::String text) {
    text=text.trim().replace(utf8("\xe2\x88\x92"),"-").replace(utf8("\xe2\x80\x93"),"-").replace(utf8("\xef\xbc\x8b"),"+");
    if(text.containsChar(',')&&!text.containsChar('.')&&text.indexOfChar(',')==text.lastIndexOfChar(','))text=text.replaceCharacter(',','.');
    return text;
}
inline std::optional<Number> parse(const juce::String& input) {
    const auto s=normalise(input);if(s.isEmpty()||s.length()>128)return {};
    int i=0,digits=0;const auto digit=[](juce::juce_wchar c){return c>='0'&&c<='9';};
    if(s[i]=='+'||s[i]=='-')++i;
    while(digit(s[i])){++i;++digits;}
    if(s[i]=='.'){++i;while(digit(s[i])){++i;++digits;}}
    if(!digits)return {};
    if(s[i]=='e'||s[i]=='E'){++i;if(s[i]=='+'||s[i]=='-')++i;int exponent=0;while(digit(s[i])){++i;++exponent;}if(!exponent)return {};}
    const auto unit=s.substring(i).trim().toLowerCase();
    for(auto c:unit)if(digit(c)||c=='.'||c==','||c=='+'||c=='-')return {};
    const double value=s.substring(0,i).getDoubleValue();if(!std::isfinite(value))return {};
    return Number{value,unit,s};
}
inline std::optional<double> seconds(const juce::String& input,double displayed) {
    const auto n=parse(input);if(!n)return {};const auto& u=n->unit;
    if(u.isEmpty())return n->value/(displayed>0&&displayed<.0001?1.e6:displayed<.9995?1000:1);
    if(u=="ms"||u=="msec"||u=="millisecond"||u=="milliseconds")return n->value/1000;
    if(u=="us"||u==utf8("\xc2\xb5s")||u==utf8("\xce\xbcs")||u=="microsecond"||u=="microseconds")return n->value/1.e6;
    if(u=="s"||u=="sec"||u=="secs"||u=="second"||u=="seconds")return n->value;
    if(u=="min"||u=="mins"||u=="minute"||u=="minutes")return n->value*60;
    return {};
}
inline std::optional<double> frequency(const juce::String& input) {
    const auto n=parse(input);if(!n)return {};
    if(n->unit.isEmpty()||n->unit=="hz")return n->value;
    if(n->unit=="k"||n->unit=="khz")return n->value*1000;
    return {};
}
inline juce::String frequencyText(double value) {
    if(value>=1000)return juce::String(value/1000,3)+" kHz";
    return juce::String(value,value<100?3:1)+" Hz";
}
inline bool mute(const juce::String& text) {
    const auto s=normalise(text).toLowerCase();return s=="mute"||s=="silence"||s=="-inf"||s=="-inf db"||s=="-infinity"||s=="-infinity db"||s==utf8("-\xe2\x88\x9e")||s==utf8("-\xe2\x88\x9e db");
}
}
