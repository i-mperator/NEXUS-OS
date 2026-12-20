"""Alternate two NEXUS builds in TCG and measure QEMU CPU per completed preview frame."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
from statistics import median
import subprocess
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs='+',type=Path)
parser.add_argument('--trials',type=int,default=5)
parser.add_argument('--seconds',type=float,default=3.0)
parser.add_argument('--output',type=Path,default=Path('build/os/preview-cost.json'))
args=parser.parse_args()
assert args.trials>=1 and args.seconds>=1 and len({p.name for p in args.images})==len(args.images)
source='''// Движение полос. Пока идёт расчёт, текст редактора не меняется.
const W:u32=160;
const H:u32=96;

fn field(x:u32,y:u32)->u32 {
    return x*3+y*7;
}

fn update(p:buf,k:u32,t:u32)->u32 {
    return 0;
}

fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {
    return (field(x,y)+t)&255;
}
'''
lut=bytes(map(int,re.findall(r'\d+',Path('build/palette.h').read_text().split('{')[1])))
colors=[lut[i*3:i*3+3] for i in range(256)]
units=os.sysconf('SC_CLK_TCK')
result={'kernel':platform.release(),'cpu':platform.machine(),'qemu':subprocess.check_output(
    ['qemu-system-x86_64','-version'],text=True).splitlines()[0],'clock_ticks_per_second':units,
    'trials':args.trials,'seconds':args.seconds,'ram_mib':16,'audio':False,
    'source_sha256':hashlib.sha256(source.encode()).hexdigest(),'images':{}}
def sample(g):
    frames=int(g.cmd('scene',r'canvas pid=2 frames=(\d+) preview')[1])
    fields=Path(f'/proc/{g.p.pid}/stat').read_text().rsplit(')',1)[1].split()
    return frames,int(fields[11])+int(fields[12]),time.perf_counter()

def verify(g):
    path=Path(g.temp.name)/'shot.ppm'
    for _ in range(4):
        g.call('screendump',filename=str(path))
        data=path.read_bytes().split(b'\n',3)[-1]
        def crop(x,y,w,h):
            return b''.join(data[3*(1024*j+x):3*(1024*j+x+w)] for j in range(y,y+h))
        frame=crop(686,245,320,192)
        for t in (i for i,c in enumerate(colors) if c==frame[:3]):
            expected=b''.join(b''.join(colors[(3*x+7*y+t)%256]*2 for x in range(160))*2 for y in range(96))
            if frame==expected:
                return crop(6,189,672,452)
        time.sleep(.025)
    raise AssertionError('no complete preview frame matching any time')
editor=None
for i in range(args.trials):
    for image in args.images[::1 if i%2==0 else -1]:
        info=result['images'].setdefault(image.name,dict(sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                                                        trials=[]))
        with tempfile.TemporaryDirectory() as tmp:
            disk=Path(tmp)/'vol.img'
            disk.write_bytes(volume({'bands.nex':source}))
            with Guest(image=image,ram=16,disk=disk,rtc='2026-12-20T08:13:00') as g:
                base=free(g)
                g.move(-458,-230)
                for k in ('f2','ret','ctrl+r'):
                    g.key(k)
                g.expect('SKETCH ready=2')
                time.sleep(.3)
                current=verify(g)
                if editor is None: editor=current
                if current!=editor:
                    changed=[(i//3%672,i//3//672) for i,(a,b) in enumerate(zip(current,editor)) if a!=b]
                    print('Changed coordinates',len(changed),min(changed),max(changed))
                    for suffix,crop in [('new',current),('old',editor)]:
                        Path(f'build/os/shot-{suffix}.ppm').write_bytes(b'P6\n672 452\n255\n'+crop)
                    raise AssertionError('editor mismatch')
                n0,c0,t0=sample(g)
                time.sleep(args.seconds)
                n,c,t=sample(g)
                assert n>n0 and c>c0 and verify(g)==editor
                g.key('ctrl+shift+r')
                g.expect('SKETCH closed')
                assert free(g)==base
                cpu_ms=round((c-c0)/units*1000/(n-n0),3)
                row=dict(frames=n-n0,cpu_ticks=c-c0,cpu_ms_per_frame=cpu_ms,fps=round((n-n0)/(t-t0),2))
                info['trials'].append(row)
                print(image.name,row,flush=True)
result['editor_rgb_sha256']=hashlib.sha256(editor).hexdigest()
for info in result['images'].values():
    for key in ('cpu_ms_per_frame','fps'):
        values=[x[key] for x in info['trials']]
        info[key]=dict(median=median(values),min=min(values),max=max(values))
args.output.write_text(json.dumps(result,indent=2)+'\n')
