import csv,gzip,subprocess,pathlib,sys
root=pathlib.Path(sys.argv[1])
w=csv.writer(sys.stdout)
w.writerow('path,block,records,local_exact,onepole8,svf4,scalar,captured_continuous,initial,owner_switch,native_exact,early'.split(','))
for f in sorted(root.rglob('note-packets-*.bin.gz')):
    p=subprocess.run(['./packet_bank'],input=gzip.decompress(f.read_bytes()),capture_output=True,check=True)
    w.writerow([str(f.relative_to(root)),*p.stdout.decode().strip().split(',')])
