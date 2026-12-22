#!/usr/bin/env python3
"""Fail closed on missing or changed deterministic native audio fixtures."""
import hashlib,json,sys
from pathlib import Path
root=Path(sys.argv[1])
before={p.name:p for p in (root/'before').glob('*.wav')}
after={p.name:p for p in (root/'after').glob('*.wav')}
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
rows=[{'file':n,'before':sha(before[n]),'after':sha(after[n])} for n in sorted(before.keys()&after.keys())]
bad=[r['file'] for r in rows if r['before']!=r['after']]
ok=len(rows)==54 and before.keys()==after.keys() and not bad
report={'expected_pairs':54,'paired':len(rows),'exact_pass':ok,'changed':bad,'missing':sorted(before.keys()-after.keys()),'unexpected':sorted(after.keys()-before.keys()),'pairs':rows}
(root/'exact-default-pcm.json').write_text(json.dumps(report,indent=2))
print(f"Native default exact pairs: {len(rows)-len(bad)}/{len(rows)}; expected 54; changed={bad}")
sys.exit(0 if ok else 1)
