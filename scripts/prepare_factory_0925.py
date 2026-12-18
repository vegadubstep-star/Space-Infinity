"""Build 0.9.25 A/B states from the unchanged checked-in 0.9.23 source; preserve old bank."""
import pathlib,sys,zipfile,json,shutil,tempfile
from revoice_factory_0924 import main as old
from revoice_factory_0925 import make,sha
p=pathlib.Path(sys.argv[1]);qa=pathlib.Path(sys.argv[2]) if len(sys.argv)>2 else None
with zipfile.ZipFile(p) as z:
    m=json.loads(z.read('Bank.json'));v=m['minimum_version']
    assert len(m['presets'])==119 and z.testzip() is None and all(sha(z.read(x['file']))==x['sha256'] for x in m['presets'])
if v=='0.9.25':
    if qa is not None:assert (qa/'Factory-0924-Original.zip').is_file() and (qa/'Factory-0925-Alternative.zip').is_file()
    print('0.9.25 factory states already verified')
else:
    with tempfile.TemporaryDirectory() as tmp:
        orig=pathlib.Path(tmp)/'Factory-0924.zip'
        if v=='0.9.23':old(p,orig)
        elif v=='0.9.24':shutil.copyfile(p,orig)
        else:raise ValueError(v)
        if qa is not None:
            qa.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(orig,qa/'Factory-0924-Original.zip')
            make(orig,qa/'Factory-0925-Alternative.zip',True)
        new=pathlib.Path(tmp)/'new.zip';make(orig,new)
        shutil.copyfile(new,p)
