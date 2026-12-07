"""Keep binary resources small enough for bounded-memory native compilers."""
from pathlib import Path
import argparse, io, json, zipfile

ROOT=Path(__file__).resolve().parents[2]
def main():
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);a=p.parse_args();folder=ROOT/'native-vst3/Samples/Mapped';rows=json.loads((ROOT/'docs/preset-refresh/INSTRUMENTS.json').read_text());groups=[];current=[];size=0
 with zipfile.ZipFile(a.source) as source:
  for row in rows:
   names=[z['file'] for z in row['zones']]+[row['id']+'.sfz'];length=sum(source.getinfo(n).file_size for n in names)
   if current and size+length>5*1024*1024:groups.append(current);current=[];size=0
   current.append((row,names));size+=length
  if current:groups.append(current)
  entries=[];kept=set()
  for index,group in enumerate(groups,1):
   name=f'Infinity_Reference_Pack{index:02d}.zip';kept.add(name)
   buffer=io.BytesIO()
   with zipfile.ZipFile(buffer,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as dest:
    for row,names in group:
     entries.append((row['id'],name.replace('.','_')))
     for n in names:
      info=zipfile.ZipInfo(n,(2026,12,7,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;dest.writestr(info,source.read(n))
   path=folder/name;same=False
   if path.exists():
    with zipfile.ZipFile(path) as old,zipfile.ZipFile(io.BytesIO(buffer.getvalue())) as new:
     same=old.namelist()==new.namelist() and all(old.read(n)==new.read(n) for n in new.namelist())
   if not same:path.write_bytes(buffer.getvalue())
  for path in folder.glob('Infinity_Reference_Pack*.zip'):
   if path.name not in kept:path.unlink()
 lines=['#pragma once','#include <array>','struct FactoryMappedResource {const char* name;const char* resource;};',f'inline constexpr std::array<FactoryMappedResource,{len(entries)}> factoryMappedResources{{{{']
 lines += ['    {'+json.dumps(n)+','+json.dumps(r)+'},' for n,r in entries];lines+=['}};']
 (ROOT/'native-vst3/Source/FactoryMappedResources.h').write_text('\n'.join(lines)+'\n')
 print(f'{len(entries)} instruments split into {len(groups)} bounded binary resource packs')
if __name__=='__main__':main()
