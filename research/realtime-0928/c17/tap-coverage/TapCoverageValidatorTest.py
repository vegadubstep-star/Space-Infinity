"""Synthetic validator tests only. Never treat these rows as render evidence."""
import copy,csv,tempfile,pathlib
from validate_tap_coverage import FIELD_NAMES,FULL_FIELDS,validate_rows

def check(ok):
    if not ok:raise AssertionError("test failed")

def synthetic_row(rate,count,notes,scenario,wave):
    r=dict.fromkeys(FIELD_NAMES,0)
    host=(rate*(6 if scenario==23 else 1)+127)//128*128
    n=24 if scenario==23 else notes
    weighted=2*n*count
    r.update(rate=rate,block=128,requested_taps=count,triggered_notes=notes,
             scenario=scenario,requested_wave=wave,source=0 if wave>=0 else 1,
             wave_A=max(0,wave),wave_B=2 if wave==37 and scenario in (0,2,13) else max(0,wave),
             host_frames=host,detune=0.75,internal_frames=4*host,peak_active=n,peak_synth=n,
             active_note_frames=4*host*n,synth_note_frames=4*host*n,peak_weighted_both=weighted)
    if wave<0:
        r["detune"]=0.75 if scenario==36 else 0.
    if scenario==23:
        r["peak_released"]=16;r["released_note_frames"]=r["internal_frames"]*16
    for osc,off in (("A",scenario==8),("B",scenario==7)):
        calls=r["internal_frames"]*n;rendered=0 if off else calls
        r.update({osc+"_calls":calls,osc+"_phase_only":calls-rendered,
                  osc+"_represented":rendered*count,osc+"_weighted":rendered*count,
                  osc+"_nominal_not_suppressed":rendered*count,
                  osc+"_full16_calls":rendered if count==16 else 0,
                  osc+"_geometry16_calls":rendered if count==16 else 0,
                  osc+"_peak_weighted":0 if off else n*count})
    if scenario in (7,8):r["peak_weighted_both"]//=2
    if count==16 and scenario not in (7,8) and wave>=0:
        r[dict(FULL_FIELDS)[n]]=r["internal_frames"]
        if scenario==23:r["full_24x16x2_release16_frames"]=r["internal_frames"]
    return r

fixtures=[]
for rate in (44100,48000,96000):
    for wave in (0,37):
        for count in (1,4,7,8,12,16):fixtures.append(synthetic_row(rate,count,8,0,wave))
        for scenario in (2,13,23,38,39):fixtures.append(synthetic_row(rate,16,8,scenario,wave))
        for notes in (1,4,16):fixtures.append(synthetic_row(rate,16,notes,38,wave))
for scenario in (7,8,9,10,3,4,18,19,24,25,28):fixtures.append(synthetic_row(48000,16,8,scenario,0))
fixtures.extend([synthetic_row(48000,16,4,36,-1),synthetic_row(48000,1,8,32,-1)])

def write(path,rows):
    with path.open("w",newline="") as f:
        out=csv.DictWriter(f,fieldnames=FIELD_NAMES);out.writeheader();out.writerows(rows)

with tempfile.TemporaryDirectory(prefix="synthetic-validator-test-") as folder:
    path=pathlib.Path(folder)/"synthetic-only.csv"
    write(path,fixtures);check(validate_rows(path)==len(fixtures))
    mutations=[
      ("missing row",lambda rs:rs.pop(0)),
      ("duplicate row",lambda rs:rs.append(rs[0])),
      ("reduced oversampling",lambda rs:rs[0].update(internal_frames=rs[0]["internal_frames"]//2)),
      ("wrong waveform",lambda rs:next(r for r in rs if r["scenario"]==38 and r["requested_wave"]==37).update(wave_B=2)),
      ("short simultaneous coverage",lambda rs:next(r for r in rs if r["scenario"]==38).update(full_8x16x2_frames=1)),
      ("quiet tails not actually present",lambda rs:next(r for r in rs if r["scenario"]==23).update(full_24x16x2_release16_frames=0)),
      ("undercount unison",lambda rs:next(r for r in rs if r["requested_taps"]==16).update(A_full16_calls=0)),
      ("disabled oscillator running",lambda rs:next(r for r in rs if r["scenario"]==7).update(B_weighted=1)),
      ("fake coincident peaks",lambda rs:next(r for r in rs if r["scenario"]==38).update(peak_weighted_both=32)),
      ("negative counts",lambda rs:rs[0].update(A_weighted=-1)),
    ]
    for label,edit in mutations:
        changed=copy.deepcopy(fixtures);edit(changed);write(path,changed)
        try:validate_rows(path)
        except ValueError:pass
        else:raise AssertionError(f"validator did not reject {label}")
print(f"{len(fixtures)} synthetic rows accepted; {len(mutations)} invalid synthetic mutations rejected. No native evidence generated.")
