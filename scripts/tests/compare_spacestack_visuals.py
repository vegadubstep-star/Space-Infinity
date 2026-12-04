"""Compare actual suite captures with the untouched uploaded source renderer."""
import argparse,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageChops,ImageDraw,ImageEnhance

def compare(reference,actual,out):
    out.mkdir(parents=True,exist_ok=True);rows=[]
    for src in sorted(reference.glob('*.png')):
        dst=actual/src.name
        if not dst.is_file():raise AssertionError(f'Missing capture: {dst}')
        a=Image.open(src).convert('RGB');b=Image.open(dst).convert('RGB')
        if a.size!=b.size:raise AssertionError(f'Geometry mismatch: {src.name} {a.size} {b.size}')
        x=np.asarray(a).astype(np.float64);y=np.asarray(b).astype(np.float64);delta=np.abs(x-y)
        # Block SSIM complements direct pixel/edge inspection; it is not an
        # acceptance substitute for checking the rendered images themselves.
        h,w=x.shape[:2];h-=h%8;w-=w%8
        def blocks(z):return z[:h,:w].mean(2).reshape(h//8,8,w//8,8).transpose(0,2,1,3).reshape(-1,64)
        u,v=blocks(x),blocks(y);mu,mv=u.mean(1),v.mean(1);vu,vv=u.var(1),v.var(1);cov=((u-mu[:,None])*(v-mv[:,None])).mean(1)
        ssim=((2*mu*mv+6.5025)*(2*cov+58.5225)/((mu*mu+mv*mv+6.5025)*(vu+vv+58.5225))).mean()
        row={'file':src.name,'size':list(a.size),'mean_rgb_error':float(delta.mean()),'max_channel_error':int(delta.max()),'different_pixel_fraction':float(np.any(delta>0,2).mean()),'ssim_8px':float(ssim)};rows.append(row)
        if src.name.startswith('Effect-') and src.name.endswith('-100.png'):
            sheet=Image.new('RGB',(a.width*2,a.height+30),(15,19,23));sheet.paste(a,(0,30));sheet.paste(b,(a.width,30));d=ImageDraw.Draw(sheet);d.text((12,8),'UNTOUCHED SPACESTACK SOURCE',fill='white');d.text((a.width+12,8),'INFINITY EMBEDDED COMPONENT',fill='white');sheet.save(out/(src.stem+'-side-by-side.png'))
            diff=ImageChops.difference(a,b);ImageEnhance.Contrast(diff).enhance(8).save(out/(src.stem+'-difference-x8.png'))
            Image.blend(a,b,.5).save(out/(src.stem+'-overlay.png'))
    report={'reference':str(reference),'actual':str(actual),'captures':len(rows),'modules':15,'scales':[100,125,150,200],'all_geometry_equal':True,'maximum_mean_rgb_error':max(r['mean_rgb_error'] for r in rows),'minimum_ssim':min(r['ssim_8px'] for r in rows),'results':rows}
    report['module_views_pixel_identical']=sum(r['file'].startswith('Effect-') and r['max_channel_error']==0 for r in rows)
    report['status']='passed' if len(rows)==120 and report['module_views_pixel_identical']==60 and report['maximum_mean_rgb_error']<.25 and report['minimum_ssim']>.995 else 'review required'
    (out/'VISUAL_COMPARISON.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='results'},indent=2))
    return report['status']=='passed'

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('reference',type=Path);p.add_argument('actual',type=Path);p.add_argument('out',type=Path);a=p.parse_args();raise SystemExit(0 if compare(a.reference,a.actual,a.out) else 1)
