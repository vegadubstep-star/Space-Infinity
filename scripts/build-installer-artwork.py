"""Build Windows wizard assets from the existing, owner-approved brand artwork."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import hashlib,json
root=Path(__file__).resolve().parents[1];assets=root/'installer/Assets';assets.mkdir(exist_ok=True)
fonts=root/'native-vst3/Assets/Fonts'
def font(size,bold=False):return ImageFont.truetype(str(fonts/('BarlowSemiBold.ttf' if bold else 'BarlowRegular.ttf')),size)
def fit(name,width):
 im=Image.open(root/'native-vst3/Assets'/name).convert('RGBA');im.thumbnail((width,500),Image.Resampling.LANCZOS);return im
im=Image.new('RGB',(328,628));d=ImageDraw.Draw(im)
for y in range(628):
 t=y/627;d.line((0,y,327,y),fill=(int(21-11*t),int(30-15*t),int(40-18*t)))
for offset in range(-500,500,42):d.line((offset,628,offset+420,0),fill=(24,35,44),width=1)
d.rectangle((0,0,5,627),fill='#20dbe9');d.line((28,48,300,48),fill='#34434e',width=1)
logo=fit('InfinityMetalBadge.png',274);im.paste(logo,(27,78),logo)
d.text((29,206),'SPACE',font=font(30,True),fill='#edf4f6');d.text((29,242),'INFINITY',font=font(39,True),fill='#edf4f6')
d.text((30,306),'SYNTHESIS / REIMAGINED',font=font(14),fill='#39d7e9')
d.line((30,351,298,351),fill='#34434e');d.text((30,376),'400 FACTORY SOUNDS',font=font(18,True),fill='#e8eef2')
d.text((30,407),'TRANCE  /  HARD TRANCE',font=font(14),fill='#acbdc8');d.text((30,433),'WINDOWS x64  /  VST3',font=font(14),fill='#acbdc8')
brand=fit('OrbitalTranceBrand.png',250);im.paste(brand,(34,537),brand)
im.save(assets/'WizardSidebar.bmp');im.save(assets/'WizardSidebar.png')
# A small monogram stays legible at Windows icon sizes; use the same cyan/silver palette.
icon=Image.new('RGBA',(256,256),(0,0,0,0));g=ImageDraw.Draw(icon)
g.rounded_rectangle((8,8,248,248),radius=48,fill='#111b24',outline='#38515f',width=3)
g.polygon([(66,52),(111,52),(111,204),(66,204)],fill='#e7eef1')
g.polygon([(132,52),(193,52),(132,113)],fill='#20dbe9')
g.polygon([(132,129),(174,88),(174,204),(132,204)],fill='#acbac5')
icon.save(assets/'InfinitySetup.ico',sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
small=Image.new('RGB',(110,110),'#ffffff');resized=icon.resize((100,100),Image.Resampling.LANCZOS);small.paste(resized,(5,5),resized);small.save(assets/'WizardHeader.bmp')
files=['WizardSidebar.bmp','WizardHeader.bmp','InfinitySetup.ico'];manifest={'brand':'SPACE INFINITY / Orbital Trance','source_artwork':['native-vst3/Assets/InfinityMetalBadge.png','native-vst3/Assets/OrbitalTranceBrand.png'],'files':{f:hashlib.sha256((assets/f).read_bytes()).hexdigest() for f in files},'sidebar':[328,628],'header':[110,110],'icon_sizes':[16,24,32,48,64,128,256]};(assets/'BRANDING.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Generated branded wizard bitmaps and seven-resolution Windows icon.')
