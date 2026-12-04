#pragma once
namespace marks {
inline juce::Colour tint(int k){
 static constexpr unsigned colours[]={0x83d6ff,0xbba2ff,0x69dfce,0xf5a46e,0x79dfff,0xcbd3dc,0x84d6ff,0xe8c487,0xe8c487,0x60d7ed,0xae9afa,0x96b2ff,0x72daca,0xf2cc98,0x95dfb3};
 return juce::Colour(0xff000000u|colours[k]);
}
inline void draw(juce::Graphics& g,int k){
 static const auto paths=[]{
  const char* shapes[]={
   "M1 6 H10 Q14 6 15 4 L23 19",
   "M1 9 Q6 0 12 9 T23 9 M1 15 Q6 6 12 15 T23 15",
   "M2 2 V22 M6 5 V19 M10 7 V17 M14 9 V15 M18 10 V14 M22 11 V13",
   "M1 13 L5 5 H10 L14 19 H20 L23 12",
   "M11 4 Q1 12 11 20 M13 4 Q23 12 13 20 M6 3 Q-4 12 6 21 M18 3 Q28 12 18 21",
   "M4 3 V9 M4 15 V21 M1 9 H7 V15 H1 Z M12 3 V5 M9 5 H15 V11 H9 Z M12 11 V21 M20 3 V13 M17 13 H23 V19 H17 Z M20 19 V21",
   "M1 13 C6 13 6 3 10 4 S15 23 20 15 L23 13",
   "M1 19 H23 M3 15 V9 M7 15 V5 M11 15 V10 M15 15 V4 M19 15 V8 M23 15 V12",
   "M2 5 H19 M2 12 H13 M2 19 H22",
   "M1 19 H3 V4 H6 V19 H11 V9 H14 V19 H19 V14 H22 V19",
   "M2 12 Q7 3 12 12 T22 12 M2 17 Q7 8 12 17 T22 17 M2 7 Q7 -2 12 7 T22 7",
   "M1 12 C5 -5 18 29 23 12 M1 12 C5 29 18 -5 23 12",
   "M1 17 Q6 0 12 12 T23 7 M1 7 Q6 24 12 12 T23 17",
   "M12 1 Q13 11 23 12 Q13 13 12 23 Q11 13 1 12 Q11 11 12 1 Z",
   "M1 19 V5 H7 V19 H12 V5 H16 V19 H21 V5 H23"};
  std::array<juce::Path,15> p;
  for(int i=0;i<15;i++)p[i]=juce::Drawable::parseSVGPath(shapes[i]);
  return p;
 }();
 auto at=juce::AffineTransform::scale(.85f).translated(54,7);
 g.setColour(juce::Colours::black);g.strokePath(paths[k],juce::PathStrokeType(3),at.translated(0,-.65f));
 g.setColour(tint(k));g.strokePath(paths[k],juce::PathStrokeType(1.65f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),at);
}
}
