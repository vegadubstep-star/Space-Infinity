import pathlib,zipfile,hashlib
r=pathlib.Path('release');qa=r/'qa';out=r/'Space-Infinity-0.9.26-Sound-Design-QA.zip'
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True) as z:
    for path in qa.rglob('*'):
        if path.is_file():z.write(path,path.relative_to(qa).as_posix())
    for path in (r/'audit').rglob('*'):
        if path.is_file():z.write(path,'Reports/'+path.relative_to(r/'audit').as_posix())
    z.write('docs/Factory-Design-0925.md','Factory-Design-0925.md')
    z.write('docs/Voice-Extensions-0926.md','Voice-Extensions-0926.md')
with zipfile.ZipFile(out) as z:assert z.testzip() is None
print(out,out.stat().st_size,hashlib.file_digest(out.open('rb'),'sha256').hexdigest())
