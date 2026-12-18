from reportlab.pdfgen import canvas
from reportlab.lib.pagesizes import A4
from reportlab.lib.colors import HexColor,white
from reportlab.lib.utils import simpleSplit
from pathlib import Path
import sys
path=Path(sys.argv[1] if len(sys.argv)>1 else 'docs/Space-Infinity-0.9.27-User-Manual.pdf')
path.parent.mkdir(parents=True,exist_ok=True)
c=canvas.Canvas(str(path),pagesize=A4)
W,H=A4; BLACK=HexColor('#11151C'); CYAN=HexColor('#107D91'); DARK=HexColor('#25333F'); GREY=HexColor('#55616A'); RULE=HexColor('#DCE3E7')
def text(txt,x,y,size=11,font='Helvetica',color=DARK,leading=15,width=W-100):
    c.setFillColor(color);c.setFont(font,size)
    for line in simpleSplit(txt,font,size,width):
        c.drawString(x,y,line);y-=leading
    return y
def header(n,section,title,subtitle=None):
    c.setFillColor(BLACK);c.rect(0,H-110,W,110,fill=1,stroke=0)
    c.setFillColor(HexColor('#6FE4EF'));c.setFont('Helvetica-Bold',10);c.drawString(47,H-32,'ORBITAL TRANCE  /  SPACE INFINITY')
    c.setFillColor(white);c.setFont('Helvetica-Bold',25);c.drawString(47,H-66,title)
    c.setFont('Helvetica',10);c.drawString(47,H-88,section.upper()+'  /  0.9.27')
    c.setStrokeColor(RULE);c.line(47,45,W-47,45)
    c.setFont('Helvetica',9);c.setFillColor(GREY);c.drawString(47,28,'SPACE INFINITY  |  STUDIO GUIDE');c.drawRightString(W-47,28,str(n))
    y=H-137
    if subtitle:y=text(subtitle,47,y,11,color=GREY)-14
    return y
def section(title,body,y):
    y=text(title,47,y,13,'Helvetica-Bold',CYAN,18)-4
    for line in body:
        y=text(line,47,y,10.8,leading=15)-7
    return y-10
def box(title,body,y):
    lines=simpleSplit(body,'Helvetica',10.5,W-128);height=45+15*len(lines)
    c.setFillColor(HexColor('#E9F3F5'));c.roundRect(47,y-height+13,W-94,height,8,stroke=0,fill=1)
    text(title,60,y-6,12,'Helvetica-Bold',CYAN)
    text(body,60,y-25,10.5,width=W-128,leading=15)
    return y-height-3
def page(n,sec,t,sub,sections,callout=None):
    y=header(n,sec,t,sub)
    for h,b in sections:y=section(h,b,y)
    if callout:y=box(*callout,y)
    assert y>49,(n,y)
    c.showPage()
c.setFillColor(BLACK);c.rect(0,0,W,H,fill=1,stroke=0)
c.setStrokeColor(HexColor('#3E6570'));c.setLineWidth(1.1)
for rad in (88,116,144):
    c.circle(W-114,H-205,rad,stroke=1,fill=0)
c.setFont('Helvetica-Bold',11);c.setFillColor(HexColor('#6FE4EF'));c.drawString(49,H-72,'ORBITAL TRANCE RECORDS')
c.setFont('Helvetica-Bold',38);c.setFillColor(white);c.drawString(49,H-260,'SPACE')
c.setFont('Helvetica-Bold',49);c.drawString(49,H-320,'INFINITY')
c.setFillColor(HexColor('#6FE4EF'));c.rect(49,H-347,78,4,fill=1,stroke=0)
text('USER MANUAL',49,H-396,18,'Helvetica-Bold',white)
text('0.9.27  /  Windows x64 + macOS VST3',49,H-426,13,color=HexColor('#AFD8DD'))
text('Trance, hard trance, makina and evolving atmospheric synthesis.',49,H-484,13,color=white,width=W-160,leading=20)
text('119 factory sounds | dual oscillator architecture | modular effect rack | performance macros',49,100,10.5,color=HexColor('#AFD8DD'),width=W-100,leading=16)
c.showPage()
page(2,'Installation','Getting installed','Use the installer for your operating system. Close FL Studio and other plug-in hosts before upgrading.',[
('Windows x64',['Extract the entire distribution ZIP. Open Windows and run SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe. The setup replaces the managed Infinity VST3 bundle, not your project files or personal presets.','Manual installation: extract the portable VST3 ZIP and copy the entire SPACE INFINITY.vst3 bundle to C:/Program Files/Common Files/VST3. Do not copy only the internal module.']),
('macOS (Intel and Apple Silicon)',['Extract the distribution ZIP. Use the macOS .pkg installer for the standard /Library/Audio/Plug-Ins/VST3 location. Alternatively extract the portable VST3 ZIP and copy the complete bundle to that directory (or the corresponding per-user ~/Library directory).','This private test build is ad-hoc signed and not notarized. Apple may show a security prompt or block it; keep system protections enabled. An unsigned installer may require a trusted Developer ID distribution before public use.']),
('Scan in FL Studio',['Open Options > Manage plugins, select Find installed plugins and wait for the scan. Open Infinity as an instrument, not a mixer effect. Other VST3-capable DAWs use their own plug-in manager.','If a host is holding an old module in memory, close and reopen the host before rescanning.'])],
('Upgrade tip','Back up your own patches and projects before installing any test build. The factory bank is embedded in the managed plug-in resources; manual bank reimport is only necessary if needed.'))
page(3,'First session','Load and play','Work from a musically useful factory sound, then shape it with the front-panel controls.',[
('1. Select a sound',['Open the BANK browser and choose a category: Lead, Pads, Pluck, Acid, Bass, Stabs or Arps & Sequences. Choose a patch and play notes in its intended register.','The factory selection uses 119 original sound states. The previous factory banks included in the release are comparison backups, not extra sounds automatically installed.']),
('2. Start with your melody',['For uplifting trance try chords and melodies around 138-142 BPM. For hard trance or makina try a shorter phrase around 150-165 BPM. For a bass start with a single-note pattern in the lower register, alongside your kick.']),
('3. Use the macros',['The four assignable controls are patch-specific. Common labels include TO LEAD, ENERGY, WIDTH, SPACE, BODY, HALO, WARMTH, TONE and PUNCH. Move gradually: a macro can change several parameters together. The legacy bipolar Shape remains a separate host parameter.']),
('4. Save your work',['Use the preset browser save or Save As controls to store a personal patch. Export a portable .sipreset where supported. Keep edited sounds separate from the factory archive. DAW project state includes the connected modulation and rack state.'])],
('A/B fairly','Compare sounds at approximately the same perceived level. A louder patch is not necessarily a better patch.'))
page(4,'Synthesis','Build the core tone','Use two complementary oscillator roles, then refine the shared filter and envelope.',[
('Oscillator A and B',['Waves, pitch, tuning, gain, pan, phase and unison control the two oscillator layers. Use one for the stable musical core and the other for stereo character, contrasting harmonics or a higher/lower octave. The mix control crossfades their levels.']),
('Unison, warp and drift',['Unison adds detuned voices. Start with a small count, moderate detune and a firm centre. Use width and blend to shape the ensemble; extra voices increase CPU. Warp modes include oscillator phase modulation, mirror, PWM and sub-sourced phase modulation. The per-voice drift controls introduce subtle analogue movement.']),
('Sub, noise and weight',['Sub is a separate centred layer, following the common amplitude envelope for safe note lifetime. Choose its waveform and octave for the role. Body Density and Low Weight support the lower harmonic structure; avoid excessive stacking of low octaves. Filtered pink or white noise can add gentle air.']),
('Filter and envelopes',['Shape tone with the primary filter, filter envelope, resonance, keyboard tracking and optional serial secondary filter. The main amplitude envelope governs the note. Optional oscillator layer envelopes shape A and B independently within that note lifetime; use them to bring a halo in slowly or shorten a bright transient.'])],
('Practical starting point','Use a single centred bass layer and modest effects; add stereo detail to leads and pads by complementary layers, not only by increasing unison.'))
page(5,'Movement & effects','Modulation and depth','Use motion to serve a musical role. More effects and more routes are not automatically better.',[
('Designer LFOs',['Use the three custom LFOs to move filter cutoff, oscillator timbre/warp, gain or blend. Choose free-running slow rates for evolving pads; synced or retriggered rates for rhythmic patches. Depth and polarity determine how each route moves its destination.']),
('Performance controls',['Assign useful destinations using the existing modulation controls. Use small amounts of warp, cutoff, oscillator gain and envelope changes to create a meaningful macro. Test the whole control range to avoid clipping or unstable extremes.']),
('SpaceStack effect rack',['Insert and reorder the current rack modules. Delay provides synced stereo timing, feedback, wet filtering and ducking; reverb supplies Hall, Plate and Modulated Hall, predelay, decay, diffusion, damping and wet cuts. Use the convolver where appropriate. Chorus, phaser and flanger add movement; drive, compression and EQ shape dynamics and tone.']),
('Mix readiness',['Start with dry sound quality. Use wet-path filters to remove rumble and harsh repeats rather than hollowing out the dry sound. Leave headroom for chords and external mixing. Check bass and lead in mono and alongside other tracks.'])],
('Quick repair','If a lead disappears in mono, reduce width and detune. If a pad overwhelms the mix, lower wet mix or shorten the reverb rather than automatically removing its whole low-mid body.'))
page(6,'Support','Troubleshooting and QA','This is a test release. Native verification and subjective musical approval are different.',[
('High CPU or audio crackle',['Increase the DAW audio buffer (for example, try 256 or 512 samples during production), and test a patch with fewer unison voices. Long pad releases and multiple overlapping notes increase work. If a problem is repeatable, note the preset, tempo, sample rate, buffer size, unison and note/chord pattern.']),
('Unexpected distortion or weak low end',['Check sub level, low octave layers, Body Density, drive and final output. Start with a stable centred sub and reduce redundant low-frequency sources. Confirm the DAW is not clipping downstream.']),
('Missing preset or effects',['Rescan the new plug-in. Use BANK / Load Bank only when necessary, and never delete personal patches to repair installation. Verify the ZIP checksum in the release and keep the compared factory archives separate from your main library.']),
('Test and feedback',['The release includes objective native regression, factory-input hash, register, dry/wet safety, macro and CPU reports if all gates pass. Windows installer checks and macOS package validation are platform-specific. Actual FL Studio playback, third-party host interoperability, Intel execution (if built on Arm) and subjective sound quality still require user testing.'])],
('Support','Report reproducible issues with the exact version, patch name and host configuration to Orbital Trance.'))
c.save()
print(path)
