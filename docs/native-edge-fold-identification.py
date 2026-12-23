"""Inspect exact existing 24-bit dry WAVs from the native QA artifact.
Usage: python native-edge-fold-identification.py extracted/native-edge-quality output.csv
This identifies coincident predicted and measured folded harmonic bins;
not a substitute for warped/nonlinear reference or human listening.
"""
import csv
import pathlib
import sys
import wave
import numpy as np

root = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])

def power(path, sr):
    with wave.open(str(path), "rb") as w:
        assert w.getframerate() == sr and w.getsampwidth() == 3 and w.getnchannels() == 2
        b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    data = ((b[:,0] | (b[:,1] << 8) | (b[:,2] << 16)) ^ 0x800000) - 0x800000
    x = data.reshape(-1, 2).astype(float)[-sr:] / 8388608.
    assert len(x) == sr
    return np.sum(abs(np.fft.rfft(x * np.hanning(sr)[:,None], axis=0))**2, axis=1)

def band_power_dbc(s, center):
    return 10*np.log10(max(1e-30,s[center-1:center+2].sum()/s[879:882].sum()))

rows=[]
for sr in (44100,48000,96000):
    for shape in (0,1):
        filename=f"tone-{sr}-81-{shape}-1.wav" # note 81, raw mode, isolated 880Hz
        spectra={mode:power(root/folder/"tone"/filename,sr) for mode,folder in
                 (("4x","pass0-4x"),("1x","pass1-1x"),("1x-hq","pass2-1x-hq"))}
        # Lowest harmonic order for each predicted frequency after folding
        # at the internal 4x rate; peaks are tested against the actual WAV.
        predicted={}
        for harmonic in range(2,3000):
            fold=abs((harmonic*880+2*sr)%(4*sr)-2*sr)
            if 20<=fold<704:
                predicted.setdefault(fold,harmonic)
        ref=spectra["4x"]
        peaks=sorted((i for i in range(20,704) if ref[i]>=ref[i-1] and ref[i]>=ref[i+1]),
                     key=lambda i:ref[i],reverse=True)[:8]
        for i in peaks:
            rows.append((sr,shape,i,predicted.get(i,""),*(float(band_power_dbc(s,i)) for s in spectra.values())))
with out.open("w",newline="") as f:
    w=csv.writer(f);w.writerow(("rate","shape","peak_hz","lowest_4x_fold_harmonic","4x_dbc","1x_dbc","hq_dbc"))
    w.writerows(rows)
print(f"{len(rows)} peak rows; expected fold bin matches: {sum(bool(x[3]) for x in rows)}")
