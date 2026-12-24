"""Validate the actual checker on simulated counts, not a native test claim."""
import ast, pathlib
p=pathlib.Path(__file__).resolve().parents[2]/"scripts/run_warp_stage_0928.py"
src=ast.parse(p.read_text())
fn=[n for n in src.body if isinstance(n,ast.FunctionDef) and n.name=="validate_chunk_coverage"]
assert len(fn)==1
ns={};exec(compile(ast.Module(body=fn,type_ignores=[]),str(p),"exec"),ns)
test=ns["validate_chunk_coverage"];valid=invalid=0
for rate in (48000,96000):
    block=rate//375
    for mode in (1,3,4):
        for chunks in (1,block//64):
            r=dict(host_chunks=chunks,rendered_frames=block,sampled_frames=block//16 if mode>=3 else 0,
                   host_total_calls=1,render_setup_calls=chunks,sample_loop_calls=chunks,render_after_calls=chunks)
            test(r,rate,block,mode,44);valid+=1
            for k in r:
                for delta in (-1,1):
                    # Change exactly one count, leaving the other independent counters intact.
                    bad=r.copy();bad[k]+=delta
                    try:test(bad,rate,block,mode,44)
                    except AssertionError:invalid+=1
                    else:raise AssertionError(("invalid accepted",k,bad))
print(f"{valid} correctly accepted simulated counts; {invalid} incorrect single-field counts rejected")
