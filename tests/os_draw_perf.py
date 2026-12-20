"""TCG benchmark of exactly the same moving trail in two guest NEX profiles."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
from statistics import median
import subprocess
import tempfile
import time
import zlib
from guest import Guest
from os_live import free
from mkhome import volume

parser=argparse.ArgumentParser()
parser.add_argument('--trials',type=int,default=7)
parser.add_argument('--frames',type=int,default=96)
parser.add_argument('--image',type=Path,default=Path('build/os.img'))
parser.add_argument('--output',type=Path,default=Path('build/os/draw-cost.json'))
args=parser.parse_args()
assert args.trials>=1 and 32<=args.frames<=512
source={
    'paint':'''fn update(p:buf,k:u32,t:u32,stop:u32)->u32 {
    if t==stop {return 1;}
    return 0;
}
fn paint(p:buf,x:u32,y:u32,t:u32)->u32 {
    if y>t {return 0;}
    let start:u32=(t-y)*7%153;
    if start<=x && x<start+8 {return 128+(t-y)%128;}
    return 0;
}''',
    'draw':'''fn draw(p:buf,k:u32,t:u32,stop:u32)->u32 {
    if t==stop {return 1;}
    copy(p,160,p,0,15200);
    fill(p,0,160,0);
    fill(p,t*7%153,8,128+t%128);
    return 0;
}'''
}
def sha(data):
    return hashlib.sha256(data).hexdigest()

def frame(t):
    pixels=bytearray(160*96)
    for y in range(min(t+1,96)):
        pos=160*y+(t-y)*7%153
        pixels[pos:pos+8]=bytes([128+(t-y)%128])*8
    return bytes(pixels)

def proc_ticks(g):
    fields=Path(f'/proc/{g.p.pid}/stat').read_text().rsplit(')',1)[1].split()
    return int(fields[11])+int(fields[12])

wasm="""
import {liveProgram} from './build/sdk/core/live.mjs'
import {readFileSync} from 'node:fs'
const n=Number(process.argv[1]),app=liveProgram(readFileSync(0,'utf8'),n)
for(let i=0;i<n;i++) process.stdout.write(Buffer.from(app.next()))
if(app.next()!==null) throw Error('did not stop')
"""
units=os.sysconf('SC_CLK_TCK')
result={'kernel':platform.release(),'cpu':next(s.split(':')[-1].strip() for s in
        Path('/proc/cpuinfo').read_text().splitlines() if s.startswith('model name')),
        'qemu':subprocess.check_output(['qemu-system-x86_64','-version'],text=True).splitlines()[0],
        'mode':'TCG -cpu max -vga std -display none','image':sha(args.image.read_bytes()),
        'ram_mib':16,'audio':False,'frames':args.frames,'trials':args.trials,
        'clock_ticks_per_second':units,'profiles':{}}
reference=b''.join(frame(t) for t in range(args.frames))
result['expected_frames_sha256']=sha(reference)
for name,src in source.items():
    raw=subprocess.check_output(['node','--input-type=module','-e',wasm,str(args.frames)],
                                input=src.encode(),timeout=12)
    assert raw==reference
    result['profiles'][name]={'source_sha256':sha(src.encode()),'wasm_match':True,'samples':[]}

def measure(g,name):
    n=args.frames
    start=proc_ticks(g)
    then=time.perf_counter()
    pid=g.cmd(f'run {name}.elf {n}',r'started #(\d+) ')[1]
    row=g.expect(rf'EXIT pid={pid} status=0 slices=(\d+) preempt=(\d+) calls=(\d+) frames=(\d+) tsc=(\d+)\n',
                 timeout=8+n*.1)
    elapsed=time.perf_counter()-then
    cpu=proc_ticks(g)-start
    slices,preempt,calls,presented,tsc=map(int,row.groups())
    assert slices==preempt+calls and calls==n+2 and presented==n and tsc and cpu
    assert free(g)==base
    return dict(preemptions=preempt,syscalls=calls,frames=presented,run_tsc=tsc,cpu_ticks=cpu,
                tsc_per_frame=round(tsc/n),cpu_ms_per_frame=round(1000*cpu/units/n,4),
                fps=round(n/elapsed,3))

with tempfile.TemporaryDirectory() as tmp:
    disk=Path(tmp)/'perf.img'
    disk.write_bytes(volume({f'{name}.nex':s for name,s in source.items()}))
    with Guest(image=args.image,ram=16,disk=disk,rtc='2026-12-20T08:13:00') as g:
        base=free(g)
        g.move(-471,127)
        for name in source:
            g.cmd(f'build {name}.nex',f'built {name}.elf')
            g.expect(r'EXIT pid=\d+ status=0')
            # Untimed preflight. Compare several finished native surfaces
            # to the same independent reference used by both Wasm versions.
            pid=g.cmd(f'run {name}.elf 4294967295',r'STAGE first pid=(\d+)\n')[1]
            checks={}
            for _ in range(5):
                time.sleep(.13)
                m=g.cmd('scene',rf'canvas pid={pid} frames=(\d+) visible crc=([0-9A-F]{{8}})')
                assert zlib.crc32(frame(int(m[1])-1))==int(m[2],16)
                checks[m[1]]=m[2]
            assert len(checks)==5
            result['profiles'][name]['native_crc']=checks
            g.key('q')
            g.expect('KILL pid='+pid)
            assert free(g)==base
        for trial in range(args.trials):
            for name in list(source)[::1 if trial%2==0 else -1]:
                sample=measure(g,name)
                result['profiles'][name]['samples'].append(sample)
                print(trial,name,sample,flush=True)
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0

for name,info in result['profiles'].items():
    for key in ('tsc_per_frame','cpu_ms_per_frame','fps'):
        values=[x[key] for x in info['samples']]
        info[key]=dict(median=median(values),min=min(values),max=max(values))
        print(name,key,info[key])
args.output.write_text(json.dumps(result,indent=2)+'\n')
