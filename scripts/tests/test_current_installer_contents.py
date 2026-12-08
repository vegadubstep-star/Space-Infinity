"""Verify current deliveries using their binaries, banks and matching evidence."""
import gzip,hashlib,io,json,re,struct,zipfile
from pathlib import Path

def verify_current(archive):
    prefix=archive.name.removesuffix('_Installer.zip');version=prefix.removeprefix('SPACE_INFINITY_').removesuffix('_Windows_x64');folder=prefix+'/'
    if tuple(map(int,version.split('.'))) >= (0,9,14):
        return verify_factory60(archive,version,prefix,folder)
    if tuple(map(int,version.split('.'))) >= (0,9,9):
        return verify_factory400(archive,version,prefix,folder)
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

def verify_factory400(archive,version,prefix,folder):
    """The new embedded library has its own evidence, not the retired 300 bank."""
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        def read(name):return z.read(folder+name)
        def doc(name):return json.loads(read(name).decode('utf-8-sig'))
        m=doc('DELIVERY_MANIFEST.json');assert m['version']==version and m['active_presets']==400
        assert re.fullmatch('[0-9a-f]{40}',m['source_commit'])
        assert len(m['files'])==len(set(m['files'])) and {folder+f for f in m['files']}<=set(z.namelist())
        assert all(not f.startswith('/') and '..' not in Path(f).parts for f in m['files'])
        instructions=read('READ_ME_FIRST.md').decode('utf-8-sig').lower()
        assert version in instructions and 'no bank import' in instructions and '400' in instructions
        setup=read(prefix+'_Setup.exe');assert setup[:2]==b'MZ'
        assert hashlib.sha256(setup).hexdigest()==read('INSTALLER_SHA256.txt').decode('utf-8-sig').split()[0]
        pe=struct.unpack_from('<I',setup,0x3c)[0];assert setup[pe:pe+4]==b'PE\0\0'
        inventory=doc('audit/NATIVE_PARAMETER_INVENTORY.json');parameters=inventory['parameters']
        expected_parameters=10555 if tuple(map(int,version.split('.'))) >= (0,9,13) else 10548 if tuple(map(int,version.split('.'))) >= (0,9,12) else 10541
        assert inventory['native_version']==version and inventory['parameter_count']==len(parameters)==expected_parameters
        assert len({p['id'] for p in parameters})==expected_parameters
        assert all(p['id'].startswith('SS_') for p in parameters[1248:10532])
        assert not any(p['id'].startswith('SS_') for p in parameters[:1248]+parameters[10532:])
        compatible=doc('audit/FACTORY_400_PARAMETER_COMPATIBILITY.json')
        assert compatible['parameter_count']==expected_parameters and compatible['order_preserved'] and compatible['differences']==[]
        native=read('audit/WINDOWS_NATIVE_TESTS.txt').decode('utf-8-sig')
        count=re.search(r'100% tests passed, 0 tests failed out of (\d+)',native)
        assert count and int(count[1])>=33
        for name in ('SpaceInfinityInstalledBank','SpaceInfinityMappedSamples','SpaceInfinityTranceArp','SpaceInfinitySpaceStack'):
            assert name in native,name
        suite=doc('audit/SPACESTACK_SOURCE.json');assert suite['effects']==15 and suite['slot_capacity']==16
        assert suite['host_parameters_appended']==10532-1248 and len(suite['impulses'])==18
        assert 'largest sample delta 0.0000000000' in read('audit/SPACESTACK_NATIVE_TESTS.txt').decode()
        audit=doc('audit/FACTORY_400_VALIDATION.json');catalog=doc('audit/INSTALLED_CATALOGUE.json')
        windows=audit['windows_validation']
        assert windows['status']=='passed' and windows['source_commit']==m['source_commit']
        assert windows['native_regressions']==int(count[1]) and windows['installer_install_uninstall']=='passed'
        assert windows['test_log_sha256']==hashlib.sha256(read('audit/WINDOWS_NATIVE_TESTS.txt')).hexdigest()
        expected={'Bass':75,'Leads':110,'Plucks':85,'Pads':60,'Stabs':30,'Instruments':25,'Arps':15} if tuple(map(int,version.split('.'))) >= (0,9,13) else {'Bass':75,'Leads':95,'Plucks':80,'Pads':65,'Stabs':35,'Instruments':35,'Arps':15}
        assert catalog['active_presets']==audit['presets']==400 and catalog['categories']==audit['categories']==expected
        assert catalog['bank_sha256']==audit['bank_sha256']
        if tuple(map(int,version.split('.'))) >= (0,9,10):
            for name in ('PLAYER_GUIDE.md','TEST_IN_FL_STUDIO.md'):
                assert name in m['files'] and len(read(name))>500,name
            sound=doc('audit/SOUND_REFINEMENT_VALIDATION.json')
            # Preserve the provenance of the frozen 0.9.10 sound audit. An FX/UI
            # release must prove its own Windows build without relabelling old
            # render evidence as a fresh sound-engine measurement.
            audit_version='0.9.10' if tuple(map(int,version.split('.'))) >= (0,9,11) else version
            assert sound['native_version']==audit_version and sound['host_parameters_preserved']==10541 and sound['core_oversampling']==4
            if tuple(map(int,version.split('.'))) >= (0,9,11):
                assert 'SpaceInfinityPresetFxRack' in native
                assert f'UPDATE_{version.replace(".","")}.md' in m['files']
            required_bank_version='0.9.13' if tuple(map(int,version.split('.'))) >= (0,9,13) else '0.9.12' if tuple(map(int,version.split('.'))) >= (0,9,12) else '0.9.10'
            assert catalog['sound_quality_revision']==1 and catalog['minimum_version']==required_bank_version
            assert 'SpaceInfinitySampleFidelityCore' in native and 'SpaceInfinityAnalogueResponseCore' in native
            assert doc('audit/SOUND_REFINEMENT_WINDOWS_VALIDATION.json')['status']=='passed'
        if tuple(map(int,version.split('.'))) >= (0,9,12):
            controls=doc('audit/PRESET_REFRESH_PERFORMANCE_CONTROLS.json')
            assert controls['presets']==400 and controls['controls_per_preset']==6 and controls['independent_control_renders']==2400
            assert controls['all_controls_produce_measured_audio_changes'] and controls['repeatable_baselines']
            assert controls['calibration_only_changes_post_fx_gain_and_descriptive_text'] and controls['shipping_bank_sha256']==catalog['bank_sha256']
            control_rows=json.loads(gzip.decompress(read('audit/PRESET_REFRESH_PERFORMANCE_CONTROL_AUDIT.json.gz')))
            targets={int(p['id'][1:]):p for p in catalog['presets']}
            assert len(control_rows)==400 and {r['id'] for r in control_rows}==set(range(1,401))
            assert all(r['passed'] and r['post_fx_scalar_calibration_proven'] and r['shipping_payload_sha256']==targets[r['id']]['sha256'] for r in control_rows)
        if tuple(map(int,version.split('.'))) >= (0,9,13):
            assert int(count[1])>=42 and controls['direct_shipping_control_renders'] and controls['reference_velocity']==127
            assert all(r['metrics']['native_input_sha256']==targets[r['id']]['sha256'] and r['metrics']['fresh_instance_per_render'] for r in control_rows)
            pad_rows=json.loads(gzip.decompress(read('audit/FACTORY_400_PAD_CPU_AUDIT.json.gz')))
            expected_pads={i for i,p in targets.items() if p['category']=='Pads'}
            assert len(pad_rows)==60 and {r['id'] for r in pad_rows}==expected_pads
            assert all(r['passed'] and r['metrics']['native_input_sha256']==targets[r['id']]['sha256'] for r in pad_rows)
            budget=doc('audit/PRESET_REFRESH_PAD_PRESET_BUDGET_COMPARISON.json')
            assert budget['count']==60 and budget['core_oversampling_retained']==4
            assert budget['median_after']<budget['median_before'] and budget['maximum_after']<budget['maximum_before']
            assert audit['maximum_pre_safety_peak']<.92 and audit['shipping_render_scenarios']==3660
        assert catalog['makina_arps']==10 and catalog['trance_arps']==5
        assert audit['exact_shipping_states_with_native_payload_hashes']==400 and audit['native_render_failures']==0
        assert audit['maximum_pre_safety_peak']<1 and audit['maximum_reconstructed_true_peak_4x']<1
        rows=json.loads(gzip.decompress(read('audit/FACTORY_400_NATIVE_RENDER_AUDIT.json.gz')))
        assert len(rows)==400 and {r['id'] for r in rows}==set(range(1,401))
        assert all(r['passed'] and not r['failures'] and re.fullmatch('[0-9a-f]{64}',r['metrics']['native_input_sha256']) for r in rows)
        manifest={int(p['id'][1:]):p for p in catalog['presets']};assert len(manifest)==400
        assert all(r['name']==manifest[r['id']]['name'] and r['metrics'].get('shipping_payload_sha256',r['metrics']['native_input_sha256'])==manifest[r['id']]['sha256'] for r in rows)
        assert sum(isinstance(v,dict) and 'peak' in v for r in rows for v in r['metrics'].values())==audit['shipping_render_scenarios']
        provenance=doc('NYLON_GUITAR_PROVENANCE.json')
        assert provenance['license']=='CC0-1.0' and len(provenance['files'])==48
        branding=doc('audit/INSTALLER_BRANDING.json')
        assert branding['brand']==('Infinity / Orbital Trance' if tuple(map(int,version.split('.'))) >= (0,9,13) else 'SPACE INFINITY / Orbital Trance')
        assert {'WizardSidebar.bmp','WizardHeader.bmp','InfinitySetup.ico'}==set(branding['files'])
        for name in ('Barlow-OFL.txt','BarlowCondensed-OFL.txt','IBMPlexMono-OFL.txt'):
            assert 'SIL OPEN FONT LICENSE' in read(name).decode()
        assert 'PRIVATE_REFERENCES' not in '\n'.join(z.namelist())
    print('Factory 400 installer wrapper: native Windows checks, 400 measured states, host compatibility, embedded-library catalogue and notices passed')


def verify_factory60(archive,version,prefix,folder):
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        def read(name): return z.read(folder+name)
        def doc(name): return json.loads(read(name).decode('utf-8-sig'))
        m=doc('DELIVERY_MANIFEST.json');assert m['version']==version and m['active_presets']==60
        assert re.fullmatch('[0-9a-f]{40}',m['source_commit'])
        assert len(m['files'])==len(set(m['files'])) and {folder+f for f in m['files']}<=set(z.namelist())
        assert all(not f.startswith('/') and '..' not in Path(f).parts for f in m['files'])
        instructions=read('READ_ME_FIRST.md').decode('utf-8-sig').lower();assert version in instructions and 'no bank import' in instructions and '60' in instructions
        setup=read(prefix+'_Setup.exe');assert setup[:2]==b'MZ'
        assert hashlib.sha256(setup).hexdigest()==read('INSTALLER_SHA256.txt').decode('utf-8-sig').split()[0]
        pe=struct.unpack_from('<I',setup,0x3c)[0];assert setup[pe:pe+4]==b'PE\0\0'
        native=read('audit/WINDOWS_NATIVE_TESTS.txt').decode('utf-8-sig');assert '100% tests passed' in native and 'SpaceInfinityCircuitVoicing' in native and 'SpaceInfinityInstalledBank' in native
        inventory=doc('audit/NATIVE_PARAMETER_INVENTORY.json');assert inventory['native_version']==version and inventory['parameter_count']==len(inventory['parameters'])==10555
        compatibility=doc('audit/FACTORY_60_PARAMETER_COMPATIBILITY.json');assert compatibility['same_ids_order_defaults_ranges_and_choices'] and compatibility['parameter_count']==10555
        catalog=doc('audit/INSTALLED_CATALOGUE.json');validation=doc('audit/FACTORY_60_VALIDATION.json')
        assert catalog['active_presets']==validation['presets']==60 and catalog['categories']=={'Leads':28,'Stabs':8,'Piano & Keys':5,'Instruments':19}
        assert validation['native_render_failures']==0 and validation['macro_failures']==0 and validation['maximum_pre_safety_peak']<.93 and validation['maximum_reconstructed_true_peak_4x']<1
        windows=validation['windows_validation'];assert windows['status']=='passed' and windows['source_commit']==m['source_commit'] and windows['native_regressions']>=43 and windows['installer_install_uninstall']=='passed' and windows['test_log_sha256']==hashlib.sha256(read('audit/WINDOWS_NATIVE_TESTS.txt')).hexdigest()
        expected={int(p['id'][1:]):p for p in catalog['presets']}
        for name in ('NATIVE_RENDER_AUDIT','MACRO_AUDIT'):
            rows=json.loads(gzip.decompress(read('audit/FACTORY_60_'+name+'.json.gz')))
            assert len(rows)==60 and {r['id'] for r in rows}==set(range(1,61))
            assert all(r['passed'] and not r['failures'] and r['name']==expected[r['id']]['name'] and r['metrics']['native_input_sha256']==expected[r['id']]['sha256'] for r in rows)
        assert doc('audit/FACTORY_60_BALANCE_PHASE.json')['unresolved_flags']==0
        assert doc('audit/FACTORY_60_RESOURCE_VALIDATION.json')['passed']
        assert doc('audit/FACTORY_60_CPU_COMPARISON.json')['synthesis_oversampling']==4
        branding=doc('audit/INSTALLER_BRANDING.json');assert branding['brand']=='Infinity / Orbital Trance'
        assert 'Attribution 3.0' in read('SALAMANDER-CC-BY-3.0.txt').decode() and 'CC0 1.0' in read('VSCO-CC0-1.0.txt').decode()
        for name in ('Barlow-OFL.txt','BarlowCondensed-OFL.txt','IBMPlexMono-OFL.txt'):assert 'SIL OPEN FONT LICENSE' in read(name).decode()
    print('Factory 60 installer: measured shipping states, macros, phase/balance, 4x quality, migration checks, licences, Windows regressions and installer checksum passed')
