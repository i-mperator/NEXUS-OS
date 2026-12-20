"""Compare the complete QEMU desktop of two builds at a fixed RTC time."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import time
from guest import Guest
from measurement import image_labels

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs=2,type=Path)
opts=parser.parse_args()
labels=image_labels(opts.images)
images={}
with tempfile.TemporaryDirectory() as tmp:
    for image in opts.images:
        hashes={}
        with Guest(image=image,ram=16,rtc='2026-12-20T08:13:00') as g:
            path=Path(tmp)/'screen.png'
            for key in ('dawn','aurora'):
                if key=='aurora':
                    g.key('f6')
                    g.key('right')
                    g.cmd('music','music offline')
                    g.key('esc')
                time.sleep(.28)
                g.screenshot(path)
                hashes[key]=hashlib.sha256(path.read_bytes()).hexdigest()
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
        images[labels[image]]=hashes
    a,b=images.values()
    assert a==b and a['dawn']!=a['aurora'],images
    Path('build/os/pixels.json').write_text(json.dumps(images,indent=2)+'\n')
    print('PASS QEMU: both 1024 x 768 screenshots match',images)
