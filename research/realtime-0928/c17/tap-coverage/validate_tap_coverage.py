"""Isolated proposed release-gate supplement, for a *real* native census.

Use with the final uninstrumented timing preflight, never instead of it.
A separate native build must generate tap-coverage.csv and its provenance.
Local synthetic self-tests are validator tests, not native coverage evidence.
"""
import argparse,csv,hashlib,json,pathlib,re

FULL_FIELDS=((1,"full_1x16x2_frames"),(4,"full_4x16x2_frames"),
             (8,"full_8x16x2_frames"),(16,"full_16x16x2_frames"),
             (24,"full_24x16x2_frames"))
RENDER_FIELDS=("calls","phase_only","represented","weighted","nominal_not_suppressed",
               "full16_calls","sparse_calls","packet_calls","peak_weighted","geometry16_calls")
FIELD_NAMES=("rate","block","requested_taps","triggered_notes","scenario","requested_wave",
             "source","wave_A","wave_B","host_frames","detune","internal_frames","specialized_frames",
             "active_note_frames","released_note_frames","synth_note_frames","retirement_frames",
             "peak_active","peak_released","peak_synth","peak_weighted_both",
             *(f for _,f in FULL_FIELDS),"full_24x16x2_release16_frames",
             *(f"{o}_{f}" for o in ("A","B") for f in RENDER_FIELDS))

def sha256(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def demand(ok,msg):
    if not ok: raise ValueError(msg)
def key(r):
    return tuple(r[x] for x in ("rate","block","requested_taps","triggered_notes","scenario","requested_wave"))
def validate_rows(path):
    with path.open(encoding="utf-8-sig",newline="") as f:
        reader=csv.DictReader(f)
        demand(tuple(reader.fieldnames or ())==FIELD_NAMES,"unexpected coverage columns")
        rows={}
        for raw in reader:
            demand(None not in raw and all(v is not None for v in raw.values()),"malformed row")
            r={k:int(v) for k,v in raw.items() if k!="detune"}
            demand(all(v>=0 for k,v in r.items() if k!="requested_wave"),"negative coverage value")
            demand(float(raw["detune"])==0.75 or float(raw["detune"])==0.,"unexpected requested detune")
            k=key(r);demand(k not in rows,f"duplicate coverage row {k}");rows[k]=r

            frames=r["internal_frames"]
            demand(frames==4*r["host_frames"] and frames>0,f"not actual 4x frame coverage {k}")
            demand(r["host_frames"]%r["block"]==0,f"partial host frames {k}")
            demand(r["specialized_frames"]<=frames,f"invalid specialized frames {k}")
            demand(r["peak_released"]<=r["peak_active"]<=24 and r["peak_synth"]<=r["peak_active"],f"invalid peak note counts {k}")
            demand(r["synth_note_frames"]<=r["active_note_frames"]<=frames*r["peak_active"],f"invalid active-note totals {k}")
            demand(r["released_note_frames"]<=r["active_note_frames"] and r["released_note_frames"]<=frames*r["peak_released"],f"invalid release counts {k}")
            demand(r["retirement_frames"]<=frames*24,f"invalid retirement counts {k}")
            demand(sum(r[f] for _,f in FULL_FIELDS)<=frames,f"mutually exclusive full frame overcount {k}")
            demand(r["full_24x16x2_release16_frames"]<=r["full_24x16x2_frames"],f"invalid overlap subsection {k}")
            demand(16*r["full_24x16x2_release16_frames"]<=r["released_note_frames"],f"impossible released full frames {k}")
            full_note_frames=sum(n*r[f] for n,f in FULL_FIELDS)
            demand(full_note_frames<=r["synth_note_frames"],f"impossible full-note frames {k}")
            for n,f in FULL_FIELDS:
                if r[f]:
                    demand(r["peak_synth"]>=n and r["peak_weighted_both"]>=32*n,f"invalid simultaneous full peak {k}")
            for o in ("A","B"):
                v=lambda f:r[o+"_"+f]
                demand(full_note_frames<=v("full16_calls")<=v("geometry16_calls")<=v("calls")-v("phase_only"),f"invalid {o} geometry counts {k}")
                demand(v("sparse_calls")+v("packet_calls")<=v("calls")-v("phase_only"),f"invalid {o} dispatch counts {k}")
                demand(v("full16_calls")*16<=v("nominal_not_suppressed")<=v("weighted")<=v("represented"),f"invalid {o} nominal tap counts {k}")
                demand(v("weighted")<=frames*v("peak_weighted"),f"impossible {o} weighted peak {k}")
            demand(max(r["A_peak_weighted"],r["B_peak_weighted"])<=r["peak_weighted_both"]<=r["A_peak_weighted"]+r["B_peak_weighted"],f"inconsistent simultaneous peak {k}")

    def row(k):
        demand(k in rows,f"missing coverage fixture {k}")
        return rows[k]
    for rate in (44100,48000,96000):
        for wave in (0,37):
            for count in (1,4,7,8,12,16):
                r=row((rate,128,count,8,0,wave))
                demand(r["source"]==0 and r["wave_A"]==wave and r["wave_B"]==(0 if wave==0 else 2),
                       "historical mixed-wave fixture changed")
                demand(r["peak_active"]>=8,"insufficient held note count")
                demand(r["peak_weighted_both"]>=16*count,"insufficient held tap participation")
            for scenario in (38,39):
                for notes in ((1,4,8,16) if scenario==38 else (8,)):
                    r=row((rate,128,16,notes,scenario,wave))
                    demand(r["source"]==0 and r["wave_A"]==r["wave_B"]==wave,"not genuine both-follow fixture")
                    demand(r[dict(FULL_FIELDS)[notes]]>=rate//2,"fewer than 125 ms simultaneous full 16x2 stacks")
            for scenario in (0,2):
                r=row((rate,128,16,8,scenario,wave))
                demand(r["source"]==0 and r["wave_A"]==wave and r["wave_B"]==(0 if wave==0 else 2),
                       "historical mixed-wave fixture changed")
                demand(r["full_8x16x2_frames"]>=rate//2,"insufficient historical fixture full tap coverage")
            r=row((rate,128,16,8,13,wave))
            demand(r["source"]==0 and r["wave_A"]==wave and r["wave_B"]==(0 if wave==0 else 2),
                   "historical overlapping mixed-wave fixture changed")
            r=row((rate,128,16,8,23,wave))
            demand(r["source"]==0 and r["wave_A"]==r["wave_B"]==wave,"not genuine both-follow overlap")
            demand(r["host_frames"]>=rate*6 and r["peak_active"]==24 and r["peak_released"]>=16,
                   "insufficient sustained rapid overlap")
            demand(r["full_24x16x2_release16_frames"]>=rate,"fewer than 250 ms 768 weighted slots including 16 release notes")
    for scenario,o in ((7,"B"),(8,"A")):
        r=row((48000,128,16,8,scenario,0))
        demand(r[o+"_weighted"]==0,f"disabled oscillator {o} contributed weighted taps")
        demand(r[("A" if o=="B" else "B")+"_weighted"]>0,"both oscillators were silent")
    for scenario in (9,10,3,4,18,19,24,25,28):
        row((48000,128,16,8,scenario,0)) # local modulation/warp dispatch; other quality gates remain authoritative
    for k in ((48000,128,16,4,36,-1),(48000,128,1,8,32,-1)):
        row(k) # sample event analysis is a separate gate
    return len(rows)

def validate(csv_path,provenance,platform,commit,run):
    p=json.loads(provenance.read_text(encoding="utf-8-sig"))
    demand(re.fullmatch("[0-9a-f]{40}",commit) is not None and p["candidate"]==commit,"wrong candidate")
    demand(p["platform"]==platform and str(p["workflow_run"])==str(run),"wrong native run")
    demand(p["purpose"]=="isolated-tap-coverage-no-timing","not a separate coverage-only build")
    demand(p["oversampling"]==4 and p["unison_limit_per_oscillator"]==16,"changed quality settings")
    demand(p["coverage_sha256"]==sha256(csv_path),"coverage CSV provenance mismatch")
    for k in ("instrumented_binary_sha256","uninstrumented_binary_sha256"):
        demand(re.fullmatch("[0-9a-f]{64}",p[k]) is not None,"missing binary identity")
    demand(p["instrumented_binary_sha256"]!=p["uninstrumented_binary_sha256"],"instrumented coverage must be separate")
    return validate_rows(csv_path)

if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("csv",type=pathlib.Path);ap.add_argument("provenance",type=pathlib.Path)
    ap.add_argument("--platform",choices=("windows","macos"),required=True)
    ap.add_argument("--commit",required=True);ap.add_argument("--workflow-run",required=True)
    args=ap.parse_args()
    print(f"Accepted native coverage rows: {validate(args.csv,args.provenance,args.platform,args.commit,args.workflow_run)}")
