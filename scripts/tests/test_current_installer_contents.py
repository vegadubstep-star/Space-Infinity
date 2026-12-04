"""Verify current deliveries using their binaries, banks and matching evidence."""
import hashlib,io,json,re,struct,zipfile
from pathlib import Path

def verify_current(archive):
    prefix=archive.name.removesuffix('_Installer.zip');version=prefix.removeprefix('SPACE_INFINITY_').removesuffix('_Windows_x64');folder=prefix+'/'
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        def read(name):return z.read(folder+name)
        def doc(name):return json.loads(read(name).decode('utf-8-sig'))
        m=doc('DELIVERY_MANIFEST.json');assert m['version']==version and m['active_presets']==300 and re.fullmatch('[0-9a-f]{40}',m['source_commit'])
        assert len(m['files'])==len(set(m['files'])) and {folder+f for f in m['files']}<=set(z.namelist())
        assert all(not f.startswith('/') and '..' not in Path(f).parts for f in m['files'])
        instructions=read('READ_ME_FIRST.md').decode('utf-8-sig');assert version in instructions and 'no bank import' in instructions and 'filter section' in instructions
        setup=read(prefix+'_Setup.exe');assert setup[:2]==b'MZ';assert hashlib.sha256(setup).hexdigest()==read('INSTALLER_SHA256.txt').decode('utf-8-sig').split()[0]
        pe=struct.unpack_from('<I',setup,0x3c)[0];assert setup[pe:pe+4]==b'PE\0\0'
        inventory=doc('audit/NATIVE_PARAMETER_INVENTORY.json');assert inventory['native_version']==version and inventory['parameter_count']==len(inventory['parameters'])
        ids={p['id'] for p in inventory['parameters']};assert len(ids)==inventory['parameter_count']
        if tuple(map(int,version.split('.'))) >= (0,9,7):
            assert len(ids)>1248 and all(p['id'].startswith('SS_') for p in inventory['parameters'][1248:])
            assert not any(p['id'].startswith('SS_') for p in inventory['parameters'][:1248])
            suite=doc('audit/SPACESTACK_SOURCE.json');assert suite['effects']==15 and suite['slot_capacity']==16 and suite['host_parameters_appended']==len(ids)-1248
            assert len(suite['impulses'])==18 and 'largest sample delta 0.0000000000' in read('audit/SPACESTACK_NATIVE_TESTS.txt').decode()
        else: assert len(ids)==1248
        assert {'labWarmth','labMovement','labVariation','distFollowCutoff','gateVolSource','gateCutSource','gateResSource','gatePanSource','gateHz','sampleOscEnabled','sampleGain','subWave','noiseMode','pitchUpLimit','pitchDownLimit'}<=ids
        native=read('audit/WINDOWS_NATIVE_TESTS.txt' if 'audit/WINDOWS_NATIVE_TESTS.txt' in m['files'] else 'audit/WINDOWS_095_NATIVE_TESTS.txt').decode('utf-8-sig');assert '100% tests passed' in native and re.search(r'out of (?:29|30|31|32|33)\b',native)
        if re.search(r'out of (?:32|33)\b',native): assert 'SpaceInfinitySecondPass' in native
        if re.search(r'out of 33\b',native): assert 'SpaceInfinityStudioWorkflow' in native
        if tuple(map(int,version.split('.'))) >= (0,9,7): assert 'SpaceInfinitySpaceStack' in native and re.search(r'out of (?:31|32|33)\b',native)
        if 'audit/SOUND_USABILITY_BANK_REPORT.json' in m['files']:
            audit=doc('audit/SOUND_USABILITY_BANK_REPORT.json');assert audit['status']=='passed' and audit['presets']==300 and audit['scenes']==(1200 if tuple(map(int,version.split('.'))) >= (0,9,8) else 600) and not audit['errors']
            assert audit['maximum_true_peak']<1 and 'SpaceInfinitySoundUsability' in native and re.search(r'out of (?:30|31|32|33)\b',native)
        else:
            audit=doc('audit/STUDIO_OVERHAUL_20261202_VERIFICATION.json');assert audit['status']=='passed' and audit['presets_freshly_rendered']==300 and audit['phrase_and_stress_scenes']==600 and not audit['errors']
            assert audit['maximum_default_true_peak_4x']<1 and audit['maximum_stress_true_peak_4x']<1
        catalog=doc('audit/INSTALLED_CATALOGUE.json');assert catalog['active_presets']==len(catalog['settings'])==300
        if tuple(map(int,version.split('.'))) >= (0,9,8):
            assert 'SpaceInfinityStudioWorkflow' in native and re.search(r'out of 33\b',native)
            assert set(audit['open_macro_difference_db'])=={'open_mid','open_full'}
            compatible=doc('audit/STUDIO_WORKFLOW_PARAMETER_COMPATIBILITY.json');assert compatible['same_ids_order_defaults_ranges_and_choices'] and compatible['parameter_count']==10532
            assert doc('audit/STUDIO_WORKFLOW_ASSET_PRESERVATION.json')['source_assets_preserved']
            studio=doc('audit/STUDIO_WORKFLOW_VALIDATION.json');assert studio['status']=='local_passed' and studio['windows_preview']['status']=='passed' and studio['windows_preview']['native_regressions']==33 and studio['windows_preview']['source_commit']==m['source_commit']
            assert studio['windows_preview']['test_log_sha256']==hashlib.sha256(read('audit/WINDOWS_NATIVE_TESTS.txt')).hexdigest()
        for name,bank in catalog['banks'].items():
            data=read(name);digest=hashlib.sha256(data).hexdigest();assert digest==bank['sha256']==audit['bundled_bank_sha256s'][name]==read(name+'.sha256').decode('utf-8-sig').split()[0]
            with zipfile.ZipFile(io.BytesIO(data)) as inner:
                assert inner.testzip() is None
                for p in json.loads(inner.read('Bank.json'))['presets']:assert hashlib.sha256(inner.read(p['file'])).hexdigest()==p['sha256']
        assert 'SIL OPEN FONT LICENSE' in read('Barlow-OFL.txt').decode()
        for notice in ('BarlowCondensed-OFL.txt','IBMPlexMono-OFL.txt'):
            if notice in m['files']:assert 'SIL OPEN FONT LICENSE' in read(notice).decode()
    print('Current installer wrapper: Windows tests, host parameter mappings, 300 presets, bank hashes, notices and installer checksum passed')
