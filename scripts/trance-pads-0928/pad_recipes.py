# Original Infinity pad recipes: existing IDs/names deliberately retained for project/automation migration.
# Each row independently voiced: family; osc A/B (wave, octave, count, cents, width, dB);
# layer mix; LP mode/cutoff/resonance, secondary highpass; amp attack/decay/sustain/release;
# B's independent layer attack/sustain, source movement: (target,Hz,normalised depth,phase);
# wet chain (type, controls) assembled by author.py.
# src waves: 0 saw,1 pulse,2 sine,3 triangle,6 rounded saw,7 fold,8 double sine,
# 10 Ah,11 Oh,12 Ee,13 reed,14 hollow,15 brass,16 soft brass,17 organ,18 drawbar,
# 19 glass,20 bell,37 parabola,38 skew tri,42 odd saw,43 even,46 reese,47 super pulse,48 string.
R = {
"Afterimage Vault": ("Spectral tides", (30,0,3,6,.44,-4),(37,0,1,0,.0,-9),.30,0,2250,.12,80,.95,3.6,.86,4.5,1.65,.82,("wavetableScan",.046,.11,.08),("cutoff",.037,.011,.56),("mix",.081,.065,.31),"DR","A slowly rotating custom spectrum with a steady parabolic centre; broad, dark-to-luminous swells."),
"Analog Stratus": ("Vintage analogue strings", (1,0,3,6,.51,-4),(14,0,3,10,.66,-8),.31,5,2100,.18,95,.43,2.9,.91,2.6,.74,.84,("osc1WarpAmount",.21,.13,.19),("cutoff",.076,.019,.60),("mix",.10,.048,.34),"CR","Breathing pulse-width ensemble, beautifully centred with the VCA and ZDF circuit colouring the low mids."),
"Convergence": ("Euphoric harmonic ensemble", (44,0,7,10,.62,-4),(47,0,3,13,.78,-8),.43,0,2380,.16,110,.25,2.0,.90,2.7,.49,.82,("cutoff",.11,.027,.09),("mix",.067,.045,.53),("osc2Detune",.10,.04,.32),"DR","Forward-moving triple-saw and super-pulse chorusing, a richer reed-like middle and more focused rising attack."),
"Crimson Orbit": ("Dark cinematic drone", (46,-1,3,8,.35,-10),(42,0,1,0,0,-6),.64,4,1130,.24,65,1.25,3.4,.86,4.8,1.9,.76,("mix",.046,.09,.06),("cutoff",.031,.012,.46),("oscMelt",.071,.045,.74),"PR","A dark reed-like subharmonic foundation, filtered odd-harmonic layer, sweeping shadow rather than bright saws."),
"Eighth Light": ("Rhythmic gated lift", (6,0,5,10,.68,-6),(4,1,1,0,0,-12),.26,0,4400,.10,162,.17,1.9,.94,1.6,.43,.8,("cutoff",.084,.025,.21),("mix",.046,.10,.52),("osc2Gain",.13,.027,.36),"GDR","A gentle tempo-shaped gate on a bright saw bed; syncopated octave flicker, dotted-delay space."),
"Far Meridian": ("Distant brass horizon", (15,0,3,5,.38,-6),(17,-1,1,0,0,-12),.28,3,1240,.27,105,.82,3.1,.87,3.5,1.32,.74,("cutoff",.062,.038,.03),("mix",.041,.065,.48),("res",.085,.032,.65),"RD","A breathy, distant band-pass brass texture with warm low organ support and long diffused echoes."),
"First Light": ("Flagship supersaw bloom", (0,0,8,15,.71,-5),(6,0,8,24,.91,-9),.35,0,4700,.11,118,.42,2.5,.93,3.4,.81,.86,("cutoff",.068,.036,.13),("mix",.049,.064,.58),("osc2Detune",.089,.045,.37),"CDR","Full eight-plus-eight detuned supersaw pad with a stable middle, shimmering edges and a wide concert-hall bloom."),
"Fracture Choir": ("Celestial vowel morph", (10,0,3,8,.55,-4),(12,0,3,11,.76,-9),.43,0,3450,.10,140,.69,3.3,.86,4.3,1.25,.8,("mix",.072,.17,.13),("cutoff",.049,.019,.64),("osc2Gain",.032,.04,.39),"CR","A warm Ah choir opening organically into a brighter Ee texture, spacious but never hollow."),
"Glacial Beam": ("High iridescent air", (19,0,3,7,.61,-9),(20,1,1,0,0,-17),.27,0,5750,.08,220,1.17,2.4,.79,4.9,1.92,.61,("osc2Gain",.061,.06,.16),("cutoff",.044,.027,.54),("mix",.035,.09,.73),"DR","Fine icy glass harmonics with a delayed high bell halo and a very wide, filtered tail."),
"Glass Sanctuary": ("Soft electric glass", (8,0,3,4,.37,-5),(37,0,1,0,0,-8),.48,5,2900,.11,100,.52,4.0,.80,3.2,.91,.92,("mix",.109,.12,.12),("cutoff",.042,.017,.65),("osc2Gain",.073,.04,.33),"R","A rounded double-sine tone supported by parabolic warmth; intimate plate space, not a metallic supersaw."),
"Ice Cathedral": ("Cathedral strings", (48,0,3,6,.59,-5),(12,1,1,0,0,-13),.24,0,4600,.12,135,1.12,4.5,.91,5.0,2.2,.74,("mix",.042,.09,.12),("cutoff",.029,.026,.71),("osc2Gain",.067,.045,.37),"CR","Bowed-string harmonics beneath an airy octave choir; slowly opening vaulted-hall depth."),
"Living Current": ("Liquid phased reeds", (13,0,3,6,.46,-5),(38,0,3,12,.68,-8),.44,0,3000,.18,160,.35,2.5,.86,2.8,.79,.83,("cutoff",.16,.048,.06),("mix",.093,.12,.59),("oscMelt",.05,.10,.31),"PDR","Phase-swept woody reeds and skew-triangle, with audible evolving midrange ripples."),
"Low Altitude Choir": ("Sacred low choir", (11,0,3,5,.41,-4),(3,-1,1,0,0,-14),.23,4,1450,.16,57,.86,3.7,.94,4.7,1.5,.71,("cutoff",.039,.013,.17),("mix",.028,.074,.64),("osc2Gain",.067,.031,.43),"R","Weighty, subdued Oh chant character with a soft lower triangle and a warm cavernous hall."),
"Midnight Carrier": ("Nocturnal analogue bed", (7,0,1,0,0,-5),(29,-1,3,9,.48,-12),.48,5,950,.20,70,1.42,4.0,.84,5.6,2.1,.76,("mix",.038,.15,.20),("cutoff",.026,.011,.69),("osc2Gain",.064,.05,.35),"PR","Dark folded sine and low subharmonics, subtle phase swirl and an extremely slow tonal arrival."),
"Open Water": ("Ocean swell", (38,0,5,7,.55,-4),(0,0,7,17,.83,-11),.39,0,2900,.12,108,.72,3.5,.9,4.0,1.35,.88,("mix",.058,.13,.08),("cutoff",.044,.024,.61),("osc2Gain",.091,.034,.34),"CR","Silky skew-triangle body; the seven-voice saw surface arrives later and drifts away into a broad hall."),
"Quiet Parallax": ("Hollow analogue texture", (47,0,3,7,.55,-4),(18,0,1,0,0,-6),.39,4,1960,.16,95,.96,3.6,.82,4.1,1.5,.88,("cutoff",.054,.029,.10),("mix",.035,.10,.62),("res",.077,.04,.32),"PD","A darker, full-bodied hollow pulse and drawbar texture with slow 24 dB cutoff motion and diffused echoes."),
"Saffron Float": ("Sunlit analogue brass", (16,0,3,6,.43,-3),(17,1,1,0,0,-10),.33,5,3750,.15,130,.34,2.4,.89,2.3,.65,.82,("cutoff",.088,.031,.18),("mix",.052,.09,.56),("osc2Gain",.125,.032,.39),"CDR","Silky brass with soft octave organ highlights, an optimistic warm bed for melodic breakdowns."),
"Silicate Air": ("Weightless harmonics", (3,0,3,4,.48,-4),(43,1,1,0,0,-15),.31,0,6800,.06,240,1.30,4.4,.83,5.2,2.0,.66,("osc2Gain",.044,.066,.07),("mix",.031,.13,.50),("cutoff",.057,.02,.77),"DR","Clean triangle and octave even harmonics; a delicate breath above the bass and lead, almost weightless."),
"Silk Foundry": ("Velvety trance ensemble", (6,0,7,10,.55,-4),(48,0,5,14,.75,-9),.41,0,2450,.10,85,.58,3.0,.93,3.8,1.14,.84,("mix",.064,.10,.13),("cutoff",.038,.025,.67),("osc2Detune",.082,.045,.38),"CR","Rounded saws and string resonance; a full low-mid fabric with rich slow stereo chorus."),
"Soft Apparition": ("Ghost voice", (2,0,1,0,0,-6),(11,0,3,6,.59,-5),.57,0,2700,.12,97,1.06,3.8,.88,5.1,1.75,.79,("mix",.051,.16,.11),("cutoff",.035,.017,.59),("osc2Gain",.076,.043,.39),"DR","A sine foundation with an emergent ghostly Oh vowel, long pre-delay and diffuse space."),
"Starfield Crossing": ("Astral bell canopy", (20,1,1,0,0,-15),(37,0,3,5,.57,-5),.70,0,5100,.08,170,.44,2.0,.76,4.0,.92,.9,("osc1Gain",.081,.065,.22),("mix",.047,.08,.65),("cutoff",.066,.024,.38),"DR","Soft bell accents dissolve into parabolic chords; dotted-quarter stereo echoes create depth."),
"Velvet Atlas": ("Deep ribbon strings", (16,0,3,5,.37,-4),(42,0,3,8,.55,-10),.39,5,1700,.14,75,.92,3.9,.90,4.2,1.42,.77,("mix",.035,.11,.09),("cutoff",.048,.019,.68),("oscMelt",.076,.075,.41),"CR","Close, dark soft-brass and odd-harmonic layers with a solid centre, restrained room and silk movement."),
"Wide Horizon": ("Open festival saw halo", (0,0,8,18,.83,-6),(0,1,5,21,.92,-14),.25,0,7600,.07,185,.22,2.4,.94,2.7,.49,.72,("cutoff",.096,.054,.10),("osc2Gain",.053,.036,.63),("osc1Detune",.065,.04,.38),"DRU","Brighter, more expansive trance saw with an octave crown and shorter musical echo; cut to sit above a rolling bass."),
"Polar Chorus": ("Silvery PWM strings", (1,0,3,7,.63,-5),(5,0,3,12,.78,-9),.40,0,2550,.12,115,.64,3.1,.92,3.3,1.06,.86,("osc1WarpAmount",.142,.16,.16),("osc2WarpAmount",.091,.12,.57),("cutoff",.063,.025,.33),"CR","Two pulse widths move asynchronously, with a stereo ensemble rather than another supersaw."),
"Lunar Choir": ("Moonlit vowels", (12,0,3,5,.48,-7),(10,0,3,9,.63,-6),.55,0,2350,.19,130,1.02,4.4,.86,4.9,1.72,.78,("mix",.041,.16,.21),("cutoff",.027,.013,.55),("osc2Gain",.057,.027,.74),"PR","A breathing high vowel transitions into Ah, developing a haunting middle-register colour."),
"Nebula Strings": ("Cosmic string wash", (42,0,5,10,.71,-5),(48,1,3,13,.77,-10),.38,0,3400,.12,145,.88,4.0,.89,4.8,1.8,.74,("mix",.047,.12,.11),("cutoff",.032,.025,.60),("osc2Gain",.074,.053,.32),"CDR","Wide odd-harmonic ensemble with an independent octave bowed-string layer, growing into complex modulated space."),
}
# Hall type, pre ms, decay sec, diffusion, damping, mod depth/rate, width, mix, wet HP/LP;
# Delay sync L/R, feedback %, width, mix, HP/LP, character diffuse, ducking
# Variants independently selected per patch; values stay within TimeParams.inc. 
FX = {
"Afterimage Vault":((2,48,5.8,92,5300,32,.16,126,30,260,6700),(8,9,28,124,14,310,5800,1,18)),
"Analog Stratus":((0,25,3.3,83,4700,20,.20,108,21,240,5900),None),
"Convergence":((0,38,3.9,85,7000,17,.28,121,25,310,9200),(5,6,27,116,15,340,7800,0,24)),
"Crimson Orbit":((2,55,6.1,90,3200,18,.11,112,29,180,4300),None),
"Eighth Light":((1,18,2.4,83,6900,12,.34,110,19,330,8700),(5,6,29,115,18,370,7400,0,25)),
"Far Meridian":((0,72,4.9,93,3600,24,.13,116,27,250,5100),(8,10,20,105,12,280,4500,1,23)),
"First Light":((2,46,4.6,89,7100,24,.21,127,25,320,9200),(5,6,25,122,13,340,7900,1,23)),
"Fracture Choir":((0,36,6.1,92,4900,28,.16,119,31,270,6900),None),
"Glacial Beam":((2,63,6.8,94,8100,38,.18,137,33,420,11100),(6,9,31,129,18,490,9200,1,22)),
"Glass Sanctuary":((1,21,3.2,87,6100,15,.19,105,23,220,7900),None),
"Ice Cathedral":((0,82,7.1,95,6500,25,.14,131,34,290,8500),None),
"Living Current":((2,23,3.4,89,5400,20,.24,113,23,300,7200),(7,6,24,114,12,350,6100,0,25)),
"Low Altitude Choir":((0,61,6.6,94,3600,19,.11,106,29,180,4800),None),
"Midnight Carrier":((2,59,7.2,93,2700,31,.09,109,31,155,3500),None),
"Open Water":((2,37,5.2,90,5800,33,.14,126,28,290,7600),None),
"Quiet Parallax":(None,(8,10,33,120,22,260,4800,1,20)),
"Saffron Float":((1,26,2.8,84,5900,15,.25,109,20,240,7300),(5,8,20,111,10,310,6300,0,29)),
"Silicate Air":((2,58,6.5,92,7800,37,.15,135,34,430,10500),(6,9,27,129,15,450,8800,1,19)),
"Silk Foundry":((2,36,4.5,88,5200,27,.19,123,27,250,7200),None),
"Soft Apparition":((0,74,6.9,94,4600,23,.12,120,32,260,6100),(8,9,23,118,14,310,4800,1,21)),
"Starfield Crossing":((2,44,5.3,92,7200,26,.17,126,29,350,9500),(6,9,33,132,19,420,8500,1,21)),
"Velvet Atlas":((1,18,3.7,84,3800,15,.20,106,24,205,5100),None),
"Wide Horizon":((0,29,3.2,85,8200,17,.26,125,21,380,11200),(5,6,23,128,13,410,9400,0,29)),
"Polar Chorus":((1,28,4.0,87,5900,18,.22,115,24,270,7800),None),
"Lunar Choir":((2,68,6.3,94,4300,22,.12,122,31,260,6100),None),
"Nebula Strings":((2,51,6.5,93,6900,32,.14,133,32,300,9100),(8,9,23,120,12,380,7700,1,25)),
}
# Per-voice microdrift and saturation do not replace stable detune. 
CHORUS = {'First Light':(.16,37,17,70,135,16),'Afterimage Vault':(.13,28,20,73,117,15),'Analog Stratus':(.21,51,17,59,121,23),'Fracture Choir':(.13,30,18,70,111,15),'Ice Cathedral':(.11,33,19,65,125,18),'Open Water':(.15,43,20,66,125,21),'Saffron Float':(.26,29,13,61,96,13),'Silk Foundry':(.18,48,17,57,124,23),'Velvet Atlas':(.11,34,20,52,106,16),'Polar Chorus':(.31,55,15,66,126,24),'Nebula Strings':(.14,40,19,71,126,20)}
PHASER={'Crimson Orbit':(.07,43,480,12,12,100),'Living Current':(.18,61,1130,22,20,115),'Midnight Carrier':(.059,52,420,14,16,91),'Quiet Parallax':(.11,56,1250,28,23,130),'Lunar Choir':(.075,35,890,10,13,101)}
