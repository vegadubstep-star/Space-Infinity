"""Explicit native little-endian numeric packet validation; no raw C++ ABI states."""
import gzip
import shutil
import struct
import numpy as np

dtype=np.dtype([("frame","<u8"),("age","<u8"),("slot","<u4"),("window","<u4"),("mode","<u4"),("flags","<u4"),
    ("input","<f8",(29,)),("colour","<f8",(11,)),("voltageColour","<f8",(11,)),("before","<f8",(50,)),("after","<f8",(50,)),
    ("output","<f8",(12,)),("postBefore","<f8",(12,)),("postAfter","<f8",(12,)),("lifecycleBefore","<f8",(12,)),("lifecycleAfter","<f8",(12,))])
early_dtype=np.dtype([("frame","<u8"),("age","<u8"),("slot","<u4"),("window","<u4"),("fields","<f8",(6,))])
assert dtype.itemsize==1720 and early_dtype.itemsize==72
windows=(0,200,230,700,1000,1125,1384,1386,1452,1453,1600)
def records(log,key):
    return [tuple(line.split(",")[1:]) for line in log.splitlines() if line.startswith(key+",")]
def read_binary(path):
    with path.open("rb") as f:
        magic,cnt,block,record_size=struct.unpack("<8sQII",f.read(24))
        assert magic==b"SINP0001" and block in (128,256) and record_size==dtype.itemsize
        cap=(8*64+3*256)*24
        assert 0<cnt<=cap
        data=np.fromfile(f,dtype=dtype,count=cnt)
        earlyN,=struct.unpack("<Q",f.read(8))
        assert earlyN<=cap
        early=np.fromfile(f,dtype=early_dtype,count=earlyN)
        assert not f.read(1)
    assert len(data)==cnt and len(early)==earlyN
    assert path.stat().st_size==32+cnt*dtype.itemsize+earlyN*early_dtype.itemsize
    return block,data,early
def qualification(path,host,sc,t,log,suite,compress=True):
    block,data,early=read_binary(path)
    assert block==host//375
    cnt=len(data);earlyN=len(early)
    row,=[r for r in records(log,"QA_NOTE_PACKET_CAPTURE") if int(r[0])==sc]
    _,rb,n,sz,exact,post,drain,postExact,earlyCount=map(int,row)
    assert (rb,n,sz,post,earlyCount)==(block,cnt,dtype.itemsize,cnt,earlyN)
    assert exact==cnt,(host,sc,"offline exact stage replay",exact,cnt)
    # Post scalar replay may expose a numerical difference in the existing
    # vector route. Retain that number as a separate measurement, not a claim.
    assert 0<=postExact<=cnt
    assert np.all((data["flags"]&192)==192)
    assert np.all(data["mode"]<=4) and np.all(data["flags"]<512)
    assert int(np.count_nonzero(data["flags"]&2))==drain
    assert np.all((data["lifecycleAfter"][:,8:10])==data["output"][:,10:12])
    for field in dtype.names[6:]:
        assert np.isfinite(data[field]).all(),(sc,field)
    assert np.isfinite(early["fields"]).all()
    for q in (data,early):
        assert np.all(q["slot"]<24) and np.all(q["window"]<len(windows))
        assert np.array_equal((q["frame"]-1)//block,np.asarray(windows)[q["window"]])
        assert np.all(np.isin(q["window"],(2,6,7))|((q["frame"]-1)%block<64))
        ids=q["frame"]*24+q["slot"]
        assert np.all(ids[1:]>ids[:-1]),(host,sc,"unique ascending slot order")
    assert not np.intersect1d(data["frame"]*24+data["slot"],early["frame"]*24+early["slot"]).size
    # Adjacent samples within one generation and unchanged drain ownership
    # must carry exact state; separate old/new downstream state is explicit.
    continuity=postContinuity=0;frames=[]
    for w,cb in enumerate(windows):
        x=data[data["window"]==w];e=early[early["window"]==w]
        expected_frames=block if w in (2,6,7) else 64
        f,counts=np.unique(x["frame"],return_counts=True)
        if (t[cb]["active"],t[cb]["released"],t[cb]["midi_events"])==("24","16","0"):
            assert len(f)==expected_frames and np.all(counts==24),(host,sc,cb)
            assert len(e)==0
        elif t[cb]["active"]=="0" and cb==1600:
            assert len(x)==len(e)==0
        shared_g=shared_res=shared_level=shared_drive=shared_centre=0
        for fr in f:
            q=x[x["frame"]==fr]["input"]
            same=lambda i:int(np.all(q[:,i]==q[0,i]))
            shared_g+=same(2);shared_res+=same(5);shared_level+=same(21);shared_drive+=same(22);shared_centre+=same(25)
        pairs=postPairs=0
        for slot in range(24):
            z=x[x["slot"]==slot]
            if len(z)<2:continue
            prev,next_=z[:-1],z[1:]
            owned=(next_["frame"]==prev["frame"]+1)&(next_["age"]==prev["age"])&((next_["flags"]&2)==(prev["flags"]&2))
            assert np.array_equal(prev["after"][owned],next_["before"][owned]),(host,sc,cb,slot,"downstream state continuity")
            pairs+=int(owned.sum())
            # Existing finishVoice explicitly resets post history on drain
            # completion; never compare that transition as continuous.
            p=owned&~((prev["lifecycleBefore"][:,4]==31)&(prev["lifecycleAfter"][:,4]==32))
            assert np.array_equal(prev["postAfter"][p],next_["postBefore"][p]),(host,sc,cb,slot,"post history continuity")
            postPairs+=int(p.sum())
        continuity+=pairs;postContinuity+=postPairs
        frames.append(dict(suite=suite,rate=host,scenario=sc,window=w,callback=cb,midi_events=t[cb]["midi_events"],
            active=t[cb]["active"],released=t[cb]["released"],records=len(x),early_records=len(e),actual_frames=len(f),
            min_per_frame=int(counts.min()) if len(counts) else 0,max_per_frame=int(counts.max()) if len(counts) else 0,
            draining=int(np.count_nonzero(x["flags"]&2)),batch=int(np.count_nonzero(x["flags"]&8)),
            generations=len(set(zip(map(int,x["slot"]),map(int,x["age"])))),
            continuous_stage_pairs=pairs,continuous_post_pairs=postPairs,shared_filter_g_frames=shared_g,shared_res_frames=shared_res,
            shared_gain_frames=shared_level,shared_drive_frames=shared_drive,shared_centre_frames=shared_centre))
    summary=dict(suite=suite,rate=host,scenario=sc,records=cnt,early_records=earlyN,exact_stage_replays=exact,exact_post_scalar_replays=postExact,
        draining=drain,continuous_stage_pairs=continuity,continuous_post_pairs=postContinuity,
        filter_modes=";".join(map(str,np.unique(data["mode"]))),
        stereo_records=int(np.count_nonzero(data["flags"]&1)),batch_records=int(np.count_nonzero(data["flags"]&8)),
        match_records=int(np.count_nonzero(data["flags"]&16)),circuit_records=int(np.count_nonzero(data["flags"]&32)),
        pressure_records=int(np.count_nonzero(data["flags"]&256)),secondary_active_records=int(np.count_nonzero(data["input"][:,9])),
        character_records=int(np.count_nonzero(data["input"][:,7])),local_drive_records=int(np.count_nonzero(data["input"][:,22])),
        colour_active_records=int(np.count_nonzero(data["colour"][:,9])),voltage_active_records=int(np.count_nonzero(data["voltageColour"][:,9])))
    if compress:
        with path.open("rb") as f,gzip.open(str(path)+".gz","wb",compresslevel=4) as z:shutil.copyfileobj(f,z)
        path.unlink()
    return frames,summary
