#!/usr/bin/env python3
"""Check expected old and newly revoiced banks independently, not old=new.
All original installer and actual project state rollback tests remain active."""
from pathlib import Path
p=Path('scripts/verify_experimental_rollback_0928.ps1')
s=p.read_text()
old='if ((Get-FileHash (Join-Path $time "old\\SPACE INFINITY.vst3\\$bankRel")).Hash -ne (Get-FileHash (Join-Path $time "new\\SPACE INFINITY.vst3\\$bankRel")).Hash) { throw \'Factory bank differs from rollback version.\' }'
new='''$migration=Get-Content -LiteralPath (Join-Path $release 'pad-audit/PAD_MIGRATION.json') -Raw | ConvertFrom-Json
$oldBank=(Get-FileHash (Join-Path $time "old\\SPACE INFINITY.vst3\\$bankRel")).Hash.ToLower()
$newBank=(Get-FileHash (Join-Path $time "new\\SPACE INFINITY.vst3\\$bankRel")).Hash.ToLower()
if ($oldBank -ne $migration.original_archive_sha256 -or $newBank -ne $migration.refreshed_archive_sha256 -or $oldBank -eq $newBank -or $migration.changed_pad_states -ne 26 -or $migration.untouched_states -ne 93) { throw 'Factory pad migration hashes do not match audited old/new resources.' }'''
assert s.count(old)==1
s=s.replace(old,new)
old2='if ((Get-FileHash -LiteralPath $binary).Hash -ne $hash) { throw "Wrong installed binary $version" }'
new2=old2+'''
    $expectedBank=if ($version -eq '0.9.27') {$oldBank} else {$newBank}
    if ((Get-FileHash -LiteralPath (Join-Path $installed $bankRel)).Hash.ToLower() -ne $expectedBank) { throw "Wrong installed factory bank $version" }
    Write-Output "INSTALLED FACTORY BANK VERIFIED $version $expectedBank"
'''
assert s.count(old2)==1
s=s.replace(old2,new2)
p.write_text(s)
