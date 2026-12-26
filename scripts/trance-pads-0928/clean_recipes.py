"""Third voicing pass, specifically from Daniel's feedback: not 26 variations of one metallic pad.
Each design has distinct source mixture, register, contour and colour, before FX.
The multi-tap neutral setting uses the direct equal-power Gin geometry."""
from pad_recipes import R, FX, CHORUS, PHASER
# recipe: family; A, B = (wave, octave, taps, cents, width, dB);
# mix; filter, cutoff, res, HP; envelope A(D/S/R), B attack/sustain; movement; fx; purpose.
R.update({
"First Light":("Classic euphoric supersaw", (0,0,8,12,.96,-5),(6,0,5,17,.93,-10),.32,1,3300,.08,85,.38,2.5,.94,3.2,.62,.8,("cutoff",.072,.052,.13),("mix",.051,.09,.59),("osc2Detune",.087,.035,.37),"CDR","Main-stage saw bloom; direct even-power stereo taps, rounded-saw body, warm resonant low-pass."),
"Wide Horizon":("Festival octave halo",(0,0,8,20,1,-6),(0,1,7,13,1,-15),.25,1,6200,.06,130,.14,2.2,.95,2.8,.42,.8,("cutoff",.09,.05,.1),("osc2Gain",.061,.06,.63),("mix",.073,.06,.38),"DRU","Expansive open positive trance pad, octave lift and longer rhythmic echoes."),
"Convergence":("Soft chord pulse",(0,0,5,7,.78,-5),(3,-1,1,0,0,-12),.32,4,2100,.16,80,.065,1.1,.70,1.95,.18,.78,("cutoff",.19,.05,.09),("mix",.08,.11,.53),("osc2Gain",.12,.07,.32),"DR","Quick rounded, soft pad-pluck with solid triangle support; short musical tails."),
"Analog Stratus":("Vintage pulse ensemble",(1,0,3,6,.82,-5),(5,0,3,9,.82,-8),.45,5,1850,.11,75,.55,3.5,.94,2.9,.75,.91,("osc1WarpAmount",.17,.16,.19),("cutoff",.061,.05,.60),("mix",.083,.08,.34),"CR","Gently moving pulse ensemble, soft analogue ladder, wide chorus rather than saw."),
"Polar Chorus":("Old school string machine",(4,0,3,4,.75,-6),(3,1,1,0,0,-15),.35,1,3900,.10,110,.20,1.6,.93,2.6,.55,.70,("osc1WarpAmount",.25,.12,.16),("mix",.093,.08,.57),("cutoff",.079,.04,.33),"CR","Bright vintage narrow-reed string-machine harmonics with octave triangle air."),
"Silk Foundry":("Low-mid velvet ensemble",(6,0,7,8,.86,-5),(3,-1,1,0,0,-15),.27,5,1900,.06,55,.80,3.5,.92,4.0,.48,.87,("cutoff",.045,.035,.13),("mix",.034,.09,.67),("osc1Detune",.064,.028,.38),"CR","Silky dark rounded-saw ensemble over a subtle low triangle; plenty of body."),
"Open Water":("Liquid triangle tide",(3,0,5,5,.83,-4),(2,1,3,7,.96,-13),.29,1,4500,.09,80,1.55,4.2,.92,4.3,2.3,.81,("mix",.037,.18,.08),("cutoff",.044,.06,.61),("osc2Gain",.057,.11,.34),"CR","Pure, slowly swelling triangle and sine halo with a pronounced layered breathing motion."),
"Afterimage Vault":("Evolving harmonic clouds",(43,0,3,5,.69,-5),(2,-1,1,0,0,-14),.30,1,2700,.08,70,1.4,4.0,.85,4.1,.92,.88,("wavetableScan",.09,.16,.08),("cutoff",.037,.052,.56),("mix",.069,.14,.31),"DR","Warm even-harmonic swell, mild morph into a darker spectrum, low sine underneath."),
"Crimson Orbit":("Dark widescreen drone",(46,-1,3,8,.56,-9),(3,0,1,0,0,-6),.58,4,950,.13,45,1.9,4.0,.96,5.0,1.5,.80,("cutoff",.034,.055,.06),("mix",.026,.15,.46),("res",.051,.035,.74),"PR","Low cinematic body and a deliberately dark, resonant horizon; no bright upper saw."),
"Midnight Carrier":("Deep nocturnal air",(2,-1,1,0,0,-8),(3,0,3,4,.72,-5),.65,5,1250,.07,45,2.1,4.8,.89,5.0,1.4,.91,("mix",.031,.13,.20),("cutoff",.021,.031,.69),("osc2Gain",.049,.08,.35),"PR","Slow sub-sine and rounded triangle drone; smooth, intimate dark analogue space."),
"Velvet Atlas":("Warm organ silk",(17,0,3,4,.7,-5),(3,-1,1,0,0,-12),.25,5,1300,.07,65,.95,3.8,.92,3.8,.62,.89,("mix",.043,.10,.09),("cutoff",.058,.05,.68),("osc2Gain",.078,.06,.41),"CR","Warm organ harmonics over lower triangle, close and soft with gentle movement."),
"Quiet Parallax":("Hollow moving organ",(18,0,1,0,0,-5),(14,0,3,5,.86,-9),.43,1,2100,.24,70,.58,2.4,.83,3.1,1.15,.77,("cutoff",.087,.10,.10),("mix",.048,.18,.62),("res",.077,.06,.32),"PD","Drawbar body plus soft hollow reed, changing resonance and rippling echo; not a saw stack."),
"Saffron Float":("Warm swelling brass",(16,0,3,5,.59,-4),(5,0,1,0,0,-12),.22,5,1480,.18,80,.20,1.7,.78,2.2,.48,.83,("cutoff",.13,.065,.18),("mix",.074,.12,.56),("osc2Gain",.12,.065,.39),"CDR","Rounded synth-brass crescendo with a subtle wide pulse; warm and sunny."),
"Far Meridian":("Mellow woodwind distance",(13,0,1,0,0,-4),(3,0,3,4,.75,-9),.5,1,1300,.20,90,.70,2.8,.85,3.2,1.7,.60,("cutoff",.052,.09,.03),("mix",.033,.21,.48),("res",.092,.06,.65),"RD","Woody reed with a separate triangle swell. Smaller, darker and more distant."),
"Fracture Choir":("Ethereal women's choir",(10,0,3,5,.86,-4),(12,1,3,6,.95,-13),.28,1,3400,.07,110,.75,3.1,.91,4.5,1.9,.78,("mix",.044,.23,.13),("cutoff",.038,.045,.64),("osc2Gain",.067,.10,.39),"CR","Open Ah choir with high, delayed Ee voices; strong separated vowel character."),
"Low Altitude Choir":("Deep sacred choir",(11,-1,3,4,.8,-6),(10,0,1,0,0,-5),.57,4,1700,.09,48,1.2,4.1,.95,4.9,1.65,.73,("mix",.027,.22,.17),("cutoff",.031,.06,.64),("osc2Gain",.046,.07,.43),"R","Lower octave Oh and higher Ah, masculine cathedral register, slow expressive vowels."),
"Lunar Choir":("Haunting distant voices",(12,0,1,0,0,-6),(11,0,3,7,.95,-6),.6,1,2200,.08,90,1.4,4.5,.85,5.1,2.4,.7,("mix",.031,.23,.21),("cutoff",.036,.08,.55),("osc2Gain",.048,.12,.74),"PR","Sparse high vowel growing into a deep Oh; haunted, more distant than Fracture."),
"Soft Apparition":("Breath and flute",(2,0,3,3,.78,-4),(11,1,1,0,0,-16),.22,1,2900,.08,110,1.70,4.2,.86,4.6,2.8,.74,("mix",.035,.22,.11),("cutoff",.054,.08,.59),("osc2Gain",.046,.15,.39),"DR","Soft sine flute with a breathy high vowel and slow spectral arrival."),
"Glass Sanctuary":("Rounded electric key pad",(8,0,1,0,0,-6),(2,0,3,5,.80,-5),.60,1,3200,.1,80,.035,1.30,.55,2.6,.70,.91,("mix",.11,.14,.12),("cutoff",.096,.06,.65),("osc2Gain",.075,.09,.33),"R","Soft rounded digital key attack with a longer warm sine sustain, no sharp glass."),
"Starfield Crossing":("Mallet clouds",(2,0,3,4,.79,-5),(20,1,1,0,0,-13),.29,1,3500,.07,105,.08,2.2,.73,3.7,.03,.16,("osc2Gain",.071,.12,.22),("mix",.035,.11,.65),("cutoff",.087,.08,.38),"DR","A restrained rounded bell accent decays into warm sine chords, long musical delay."),
"Glacial Beam":("Breathing high air",(3,1,3,5,.94,-8),(2,0,1,0,0,-9),.38,1,5100,.06,135,1.60,4.5,.77,5.5,2.1,.64,("osc2Gain",.05,.16,.16),("cutoff",.039,.09,.54),("mix",.028,.14,.73),"DR","Lightweight airy high triangle and a softer fundamental, filtered pink-noise breath."),
"Silicate Air":("Soft octave heaven",(2,0,3,5,.92,-5),(3,1,3,7,.98,-13),.32,1,4400,.05,165,0.96,4.4,.87,5.1,1.8,.76,("osc2Gain",.057,.17,.07),("mix",.034,.16,.50),("cutoff",.075,.055,.77),"DR","Airy high-register octave softness, delay haze and transparent stereo, no metal waves."),
"Eighth Light":("Trance pulse bed",(6,0,5,11,.88,-6),(3,1,3,8,.91,-12),.29,1,3750,.12,115,.12,1.8,.95,2.1,.24,.79,("cutoff",.12,.075,.21),("mix",.08,.1,.52),("osc2Gain",.14,.1,.36),"GDR","Rhythmic stereo pad with clearly audible smoothed trance gating."),
"Living Current":("Liquid rotating harmonic pad",(38,0,3,5,.82,-5),(13,0,3,9,.93,-9),.40,1,2300,.18,105,.48,2.7,.87,3.2,1.02,.81,("cutoff",.12,.10,.06),("mix",.078,.17,.59),("osc2Gain",.065,.10,.31),"PDR","Skew-triangle and reed moving in rhythmic waves; slow phaser with solid root."),
"Ice Cathedral":("Cathedral orchestral ensemble",(1,0,3,5,.87,-5),(10,1,1,0,0,-14),.25,4,2600,.12,92,1.05,4.6,.93,5.1,2.2,.74,("mix",.043,.19,.12),("cutoff",.031,.08,.71),("osc2Gain",.057,.14,.37),"CR","Soft brushed pulse strings and a high cathedral choir, warm ladder-like roll-off."),
"Nebula Strings":("Expansive bowed string cloud",(48,0,3,4,.81,-9),(3,0,3,8,.96,-4),.64,5,2000,.10,75,.90,3.5,.86,4.7,1.35,.84,("mix",.051,.20,.11),("cutoff",.032,.065,.60),("osc2Gain",.063,.11,.37),"CDR","Slow bowed harmonic texture underneath the dominant round triangle, wide lush hall.")
})
# Independent/contrasting effects; high wet cuts are always intentional.
# Existing entries have distinct delay & reverb times. Update only ones whose voicing requires expressively different effects.
CHORUS.update({"Analog Stratus":(.27,48,17,65,145,28),"Polar Chorus":(.38,57,20,70,150,31),"First Light":(.19,35,18,78,142,18),"Silk Foundry":(.12,44,22,62,140,25),"Open Water":(.095,52,23,67,148,30),"Ice Cathedral":(.11,43,21,71,143,24),"Nebula Strings":(.14,42,22,60,145,27)})
# Source phase, pitch and analogue colour are deliberately individually authored.
WARM={
"First Light":(.12,.00,.0,.0,.0),"Wide Horizon":(.10,.0,0.,0.,0.),"Convergence":(.18,.035,0.,0.,.02),
"Analog Stratus":(.24,.0,.0,.0,.04),"Polar Chorus":(.23,.02,0.,0.,.025),"Silk Foundry":(.21,.025,0.,0.,.06),
"Crimson Orbit":(.15,.03,.0,.0,.045),"Midnight Carrier":(.14,.0,.0,.0,.02),"Velvet Atlas":(.19,.0,0.,0.,.045),
"Saffron Float":(.28,.035,0.,0.,.06),"Ice Cathedral":(.18,.01,0.,0.,.03),"Nebula Strings":(.14,0.,0.,0.,.02),
"Quiet Parallax":(.16,.015,0.,0.,.04),"Far Meridian":(.12,.0,0.,0.,.02)
}
# Analog character, intentional A/B Melt, no artificial signature, no density, light filter input.
# Numeric voice-specific overrides are not blanket presets.
SPECIAL={
"First Light":dict(osc1Pan=-.12,osc2Pan=.13,osc1Tune=-.35,osc2Tune=.55),
"Wide Horizon":dict(osc1Pan=-.09,osc2Pan=.15,osc1Tune=-.6,osc2Tune=.8),
"Convergence":dict(ampAttackCurve=-.2,filterEnvAmount=1.7,osc1Tune=0,osc2Tune=0),
"Analog Stratus":dict(osc1Warp=3,osc1WarpAmount=.12,osc2Warp=3,osc2WarpAmount=.09,filterEnvAmount=.4),
"Polar Chorus":dict(osc1Warp=3,osc1WarpAmount=.11,osc2Warp=0,osc2WarpAmount=0),
"Open Water":dict(ampAttackCurve=.38,osc1Tune=-.21,osc2Tune=.6,osc1Pan=-.20,osc2Pan=.22),
"Afterimage Vault":dict(wavetableScan=.10,osc2WTPos=0,osc1Tune=-.3,osc2Tune=0),
"Crimson Orbit":dict(filterEnvAmount=.25,osc1Tune=-.7,osc2Tune=.7),
"Midnight Carrier":dict(osc1Tune=0,osc2Tune=0,noiseLevel=.003,filterEnvAmount=.18),
"Velvet Atlas":dict(osc1Tune=0,osc2Tune=0,filterEnvAmount=.2),
"Quiet Parallax":dict(osc1Tune=0,osc2Tune=-.6,filterEnvAmount=.7),
"Saffron Float":dict(filterEnvAmount=2.7,filterSustain=.42,filterDecay=1.4),
"Far Meridian":dict(filterEnvAmount=.4,osc1Pan=.11,osc2Pan=-.15),
"Fracture Choir":dict(osc1Pan=-.09,osc2Pan=.21,noiseLevel=.009,filterEnvAmount=.35),
"Low Altitude Choir":dict(osc1Pan=-.10,osc2Pan=.10,osc1Tune=-.7,osc2Tune=.2),
"Lunar Choir":dict(osc1Pan=-.22,osc2Pan=.17,filterEnvAmount=.25),
"Soft Apparition":dict(noiseLevel=.034,airHighPass=1500,airPink=1,osc1Pan=-.13,osc2Pan=.23,filterEnvAmount=.15),
"Glass Sanctuary":dict(ampDecay=1.25,ampSustain=.55,osc1Tune=0,osc2Tune=0,filterEnvAmount=.5),
"Starfield Crossing":dict(osc2LayerDecay=.55,osc2LayerSustain=.15,osc2LayerRelease=.85,osc1Tune=0,osc2Tune=0),
"Glacial Beam":dict(noiseLevel=.038,airHighPass=1900,airPink=1,osc1Pan=-.15,osc2Pan=.18,filterEnvAmount=.1),
"Silicate Air":dict(noiseLevel=.020,airHighPass=2400,airPink=1,osc1Tune=0,osc2Tune=.3),
"Eighth Light":dict(osc1Tune=-.9,osc2Tune=1.0),
"Living Current":dict(osc1Tune=-.45,osc2Tune=.5,filterEnvAmount=.65),
"Ice Cathedral":dict(osc1Warp=3,osc1WarpAmount=.10,osc1Pan=-.14,osc2Pan=.22,filterEnvAmount=.33),
"Nebula Strings":dict(osc1Pan=-.15,osc2Pan=.15,filterEnvAmount=.24),
}
