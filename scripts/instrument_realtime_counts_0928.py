"""Inject only a test accessor into both baseline and candidate headers."""
from pathlib import Path
p=Path("native-vst3/Source/PluginProcessor.h")
s=p.read_text()
needle='    static constexpr int processingOversampling=4;'
addition='''
    // Native offline harness calls only after processBlock, never concurrently.
    // No extra work or mutable instrumentation inside the audio callback.
    std::array<int,2> activeVoiceCountsForTesting() const noexcept {
        std::array<int,2> result{};
        for(const auto& v:voices)if(v.active){++result[0];if(v.released)++result[1];}
        return result;
    }
'''
assert s.count(needle)==1
if "activeVoiceCountsForTesting" not in s:p.write_text(s.replace(needle,needle+addition))
