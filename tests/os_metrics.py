"""Measure build variants in alternating order, not concurrently. No host files as disks."""
import argparse
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile
import time
from guest import Guest
from measurement import image_labels

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs='+',type=Path)
parser.add_argument('--runs',type=int,default=5)
parser.add_argument('--output',type=Path,default=Path('build/os/boot-metrics.json'))
options=parser.parse_args()
assert options.runs>=3
def version(*argv):
    return subprocess.check_output(argv,text=True).splitlines()[0]

def measure(boot,graphical):
    with tempfile.TemporaryDirectory() as tmp:
        disk=Path(tmp)/'volume.img'
        subprocess.run(['python3','tools/mkhome.py',str(disk)],check=True)
        started=time.perf_counter_ns()
        with Guest(disk=disk,image=boot,ram=32,vga='std' if graphical else 'none') as g:
            ms=(time.perf_counter_ns()-started)/1e6
            count=int(g.cmd('mem',r'free (\d+) /').group(1))
            app_ms=[]
            io_ms=[]
            if not graphical:
                for i in range(13):
                    t=time.perf_counter_ns()
                    g.cmd('run fib 31','fib = 1346269')
                    g.expect(r'EXIT pid=\d+ status=0')
                    app_ms.append((time.perf_counter_ns()-t)/1e6)
                    t=time.perf_counter_ns()
                    g.cmd(f'write boot entry-{i}',r'saved revision \d+')
                    io_ms.append((time.perf_counter_ns()-t)/1e6)
                assert int(g.cmd('mem',r'free (\d+) /').group(1))==count
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
    return dict(boot_ms=ms,free_pages=count,app_ms=app_ms,write_ms=io_ms)

labels=image_labels(options.images)
images={labels[p]:{'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'console':[],'desktop':[]}
        for p in options.images}
for n in range(options.runs):
    for image in options.images[::1 if n%2==0 else -1]:
        info=images[labels[image]]
        for graphical,kind in [(False,'console'),(True,'desktop')]:
            info[kind].append(measure(image,graphical))
    print('run',n+1,'of',options.runs,flush=True)
def summary(xs):
    return dict(min=min(xs),median=statistics.median(xs),max=max(xs))
for name,info in images.items():
    info['summary_ms']={
        'boot_console':summary([sample['boot_ms'] for sample in info['console']]),
        'boot_desktop':summary([sample['boot_ms'] for sample in info['desktop']]),
        'app':summary([v for sample in info['console'] for v in sample['app_ms'][1:]]),
        'write':summary([v for sample in info['console'] for v in sample['write_ms'][1:]])}
    print(name,info['summary_ms'])
report=dict(cpu=next(line.split(':',1)[1].strip() for line in Path('/proc/cpuinfo').read_text().splitlines()
                     if line.startswith('model name')),compiler=version('gcc','--version'),
            qemu=version('qemu-system-x86_64','--version'),ram_mib=32,
            timings='host wall time includes launching QEMU, SeaBIOS, READY and QMP handshake; app/write include serial, first omitted',
            images=images)
options.output.write_text(json.dumps(report,indent=2)+'\n')
