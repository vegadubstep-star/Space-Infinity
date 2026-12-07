"""Archive validation and stable-key metadata/audio import regression checks."""
import importlib.util,json,struct,tempfile,unittest,zipfile
from pathlib import Path
spec=importlib.util.spec_from_file_location('factory_edits',Path(__file__).resolve().parents[1]/'import-factory-edits.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
class FactoryEdits(unittest.TestCase):
 def test_current_factory_keys(self):
  with tempfile.TemporaryDirectory() as tmp:
   root=Path(tmp);out=root/'Overrides';key='Uuser_anthem400_A400'
   xml=b'<PARAMETERS creator="Owner"><PARAM id="cutoff" value="4321"/></PARAMETERS>'
   data=struct.pack('<II',0x21324356,len(xml))+xml+b'\0'
   row=dict(factory_key=key,name='Polished keys',creator='Owner',tags='Keys, Personal',file=key+'.sipreset',metadata_only=False)
   def archive(entry):
    path=root/'current-edits.zip'
    with zipfile.ZipFile(path,'w') as z:
     z.writestr('FactoryEdits.json',json.dumps(dict(format='SPACE_INFINITY_FACTORY_EDITS_V1',presets=[entry])))
     z.writestr(entry['file'],data)
    return path
   self.assertEqual(m.import_edits(archive(row),out),1)
   self.assertEqual((out/(key+'.sipreset')).read_bytes(),data)
   self.assertEqual(json.loads((out/'metadata.json').read_text())[0]['factory_key'],key)
   before=(out/'metadata.json').read_bytes()
   for key in ('Uuser_anthem400_A000','Uuser_anthem400_A401','Uuser_other_A001'):
    with self.assertRaises(ValueError):m.import_edits(archive(dict(row,factory_key=key,file=key+'.sipreset')),out)
   self.assertEqual((out/'metadata.json').read_bytes(),before)
 def test_import_and_reject(self):
  with tempfile.TemporaryDirectory() as tmp:
   root=Path(tmp);out=root/'Overrides';xml=b'<PARAMETERS creator="Alice"><PARAM id="cutoff" value="1234"/></PARAMETERS>';data=struct.pack('<II',0x21324356,len(xml))+xml+b'\0'
   row=dict(factory_key='F1001',name='My Acid',creator='Alice',tags='Acid, Custom',file='F1001.sipreset',metadata_only=False)
   def make(row,extra=None):
    file=root/'edits.zip'
    with zipfile.ZipFile(file,'w') as z:
     z.writestr('FactoryEdits.json',json.dumps(dict(format='SPACE_INFINITY_FACTORY_EDITS_V1',presets=[row])))
     if row['file']:z.writestr(row['file'],data)
     if extra:z.writestr(extra,b'bad')
    return file
   self.assertEqual(m.import_edits(make(row),out),1);self.assertEqual((out/'F1001.sipreset').read_bytes(),data)
   metadata=dict(row,file='',metadata_only=True,tags='Acid, Updated');m.import_edits(make(metadata),out)
   self.assertEqual((out/'F1001.sipreset').read_bytes(),data);self.assertEqual(json.loads((out/'metadata.json').read_text())[0]['tags'],'Acid, Updated')
   before=(out/'metadata.json').read_bytes()
   with self.assertRaises(ValueError):m.import_edits(make(row,'../escape'),out)
   self.assertEqual((out/'metadata.json').read_bytes(),before)
   with self.assertRaises(ValueError):m.import_edits(make(dict(row,factory_key='F9999')),out)
   with self.assertRaises(ValueError):m.import_edits(make(dict(row,file='other.sipreset')),out)
if __name__=='__main__':unittest.main()
