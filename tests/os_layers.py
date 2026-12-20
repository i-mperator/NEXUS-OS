"""Measure full frame time and verify visible pixels after restacking and drags."""
import argparse
import hashlib
import json
from pathlib import Path
from statistics import median
import tempfile
import time
from guest import Guest
from measurement import image_labels

ap=argparse.ArgumentParser()
ap.add_argument('images',nargs='+',type=Path)
ap.add_argument('--trials',type=int,default=3)
ap.add_argument('--output',default='build/os/layers.json')
opts=ap.parse_args()
assert opts.trials>0
labels=image_labels(opts.images)
measurements={}
def check(image,first):
    row=measurements.setdefault(labels[image],dict(single=[],stack=[],screens={},
        sha256=hashlib.sha256(image.read_bytes()).hexdigest()))
    with tempfile.TemporaryDirectory() as tmp:
        with Guest(image=image,ram=16,rtc='2026-12-20T08:13:00') as g:
            def capture(tag):
                if not first: return
                time.sleep(.29)
                dest=Path(tmp)/'shot.ppm'
                g.call('screendump',filename=str(dest))
                row['screens'][tag]=hashlib.sha256(dest.read_bytes()).hexdigest()
            def bench(tag):
                for i in range(3):
                    g.cmd('uptime',r'dispatches \d+\n')
                    t=time.perf_counter_ns()
                    g.cmd('gfxbench',r'GFX frames=8 tsc=\d+\n',timeout=25)
                    row[tag].append(round((time.perf_counter_ns()-t)/8e6,3))
            capture('desktop')
            g.key('f3')
            capture('notes')
            bench('single')
            # Keep the terminal hidden, including the time-dependent serial logs.
            for k in ['f6','f7','f8','ctrl+f12','f12','f2']:
                g.key(k,hold=55)
            time.sleep(.2)
            capture('stack')
            bench('stack')
            if first:
                g.move(390-512,128-384)
                g.button(True)
                g.move(291,127)
                g.button(False)
                capture('right')
                g.button(True)
                g.move(-623,-205)
                g.button(False)
                capture('left')
                g.key('f8')
                capture('music')
                g.key('f12')
                g.key('down')
                capture('preview')
                g.key('f2')
                g.key('c')
                capture('dialog')
                g.key('esc')
                g.key('esc')
                g.key('esc')
                capture('close')
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
    print(labels[image],*[round(median(row[tag]),2) for tag in ('single','stack')],flush=True)

for trial in range(opts.trials):
    for image in opts.images[::1 if trial%2==0 else -1]:
        check(image,trial==0)
        Path(opts.output).write_text(json.dumps(measurements,indent=2)+'\n')
reference=next(iter(measurements.values()))['screens']
assert len(set(reference.values()))==len(reference)
for name,data in measurements.items():
    assert data['screens']==reference,(name,[k for k in reference if reference[k]!=data['screens'][k]])
print('PASS: matching QEMU screen pixels on',len(reference),'desktop layouts')
