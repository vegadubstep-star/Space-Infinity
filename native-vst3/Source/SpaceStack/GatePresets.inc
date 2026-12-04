// Each character is a sixteenth. Digits set accents, '-' holds the
// preceding level and '.' closes the gate. Four editable points per step.
struct GatePreset {const char* name;const char* steps;double curve,depth,smooth;};
inline constexpr GatePreset gates[]={
 {"Classic 8",    "9.9." "9--." "9.9." "9--.",0,100,2.0},
 {"Offbeat Lift", "..9-" "..8-" "..9-" ".69-",38,96,5.5},
 {"Ibiza Chords", "9--." ".8-." "9-.." "6.8-",52,92,7.5},
 {"Hard Gallop",  "769-" "769-" "769-" "899-",12,100,2.1},
 {"Anthem Build", "9--." "8--." "9.8." "6789",30,98,4.0}
};
inline double gateLevel(int n,int i){
 if(n==0)return (0x75u >> ((i/4)&7))&1u ? 100. : 0.;
 auto s=gates[n].steps;int j=i/4;
 while(j>0&&s[j]=='-')--j;
 if(s[j]=='.')return 0;
 double a=100.*(s[j]-'0')/9.;
 if(i%4==3&&(i==63||s[i/4+1]!='-'))return 0;
 return a;
}
