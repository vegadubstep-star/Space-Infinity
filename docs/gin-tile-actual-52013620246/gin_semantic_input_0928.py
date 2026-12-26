"""Full state identity except newly allocated Rack UI slot UUIDs.

Both the actual unmodified factory bytes and actual post-load stress-state bytes
are retained. No production DSP or serialized state is modified by this check.
The sole semantic exception is the documented fresh identity of new Rack slots
(created by legacy effect migration) or missing old Slot UID, plus their Fold
references. Existing factory slot identities and every sound/control field stay
exact. XML attribute order and compression bytes are not state semantics.
"""
from pathlib import Path
import hashlib, json, re, struct, zlib, xml.etree.ElementTree as ET

ALPHABET='.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'
HEX32=re.compile(r'[0-9a-fA-F]{32}')
def sha(b): return hashlib.sha256(b).hexdigest()
def parse(b):
    assert b[:4]==b'VC2!' and b[-1:]==b'\0' and struct.unpack_from('<I',b,4)[0]==len(b)-9, 'bad JUCE XML envelope'
    return ET.fromstring(b[8:-1])
def decode(s):
    n,b=s.split('.',1);out=bytearray();v=bits=0
    for c in b:
        v|=ALPHABET.index(c)<<bits;bits+=6
        if bits>=8:out.append(v&255);v>>=8;bits-=8
    assert len(out)==int(n)
    return bytes(out)

def rack(root):
    s=root.get('spaceStackRack','')
    if not s:return None
    payload=decode(s);return parse(zlib.decompress(payload,wbits=47))

def slots(tree):
    if tree is None:return {}
    assert tree.tag=='SpaceStack'
    chains=tree.findall('Chain');assert len(chains)<=1
    out={}
    if chains:
        for slot in chains[0]:
            assert slot.tag=='Slot'
            key=(slot.attrib['id'],slot.attrib['type'])
            assert key not in out and not any(k[0]==key[0] for k in out),'duplicate slot'
            out[key]=slot
    return out

def node(x):
    if x is None:return None
    # Preserve all substantive XML text, child ordering, element types and every
    # attribute value, independent of serializer attribute order or indentation.
    txt=lambda s: s if s and s.strip() else ''
    return [x.tag,sorted(x.attrib.items()),txt(x.text),txt(x.tail),[node(k) for k in x]]

def canonical(factory,loaded):
    f,l=parse(factory),parse(loaded)
    fr,lr=rack(f),rack(l)
    source=slots(fr);current=slots(lr);existing={x.get('uid') for x in source.values() if x.get('uid')}
    mapping={};seen=set();changes=[]
    for (slot,kind),x in current.items():
        uid=x.get('uid','');old=source.get((slot,kind));old_uid=old.get('uid','') if old is not None else ''
        assert uid and uid not in seen,'invalid loaded Rack slot identity';seen.add(uid)
        if old_uid:
            # An actual pre-existing identity never gets a semantic exemption.
            assert uid==old_uid, ('existing factory slot identity changed',slot,kind,old_uid,uid)
        else:
            assert HEX32.fullmatch(uid) and uid not in existing, ('unexpected fresh slot identity',slot,kind,uid)
            stable=f'generated-slot:{slot}:{kind}'
            mapping[uid]=stable;x.set('uid',stable)
            changes.append({'id':slot,'type':kind,'raw_uid':uid,'canonical_uid':stable,'reason':'missing factory UID' if old is not None else 'added slot'})
    if lr is not None:
        for ws in lr.findall('Workspace'):
            for fold in ws.findall('Fold'):
                uid=fold.get('uid','')
                if uid in mapping:fold.set('uid',mapping[uid])
    # Hash the full outer and decompressed internal XML tree. The rack is
    # replaced with its complete parsed tree, not an omitted or partial field.
    if lr is not None:l.set('spaceStackRack','@DECOMPRESSED_RACK@')
    value=json.dumps([node(l),node(lr)],ensure_ascii=False,separators=(',',':')).encode()
    return sha(value),changes

def checked_input(p,case):
    raw=(p/f'pad-{case}-input.txt').read_text().splitlines()
    assert len(raw)==5, raw
    original=(p/f'pad-{case}-factory-state.bin').read_bytes()
    loaded=(p/f'pad-{case}-loaded-state.bin').read_bytes()
    assert sha(original)==raw[2] and sha(loaded)==raw[3],'raw state SHA mismatch'
    digest,changes=canonical(original,loaded)
    return {'key':raw[0],'name':raw[1],'factory_sha':raw[2],'loaded_raw_sha':raw[3],
            'scan_routes':raw[4],'semantic_sha':digest,'generated_uid_map':changes}

