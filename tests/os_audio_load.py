"""Measure refill stalls while rendering many windows. Use temporary WAV sinks."""
import argparse
from pathlib import Path
import tempfile
import json
import hashlib
import time
import shutil
import wave
from guest import Guest

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs='+')
parser.add_argument('--trials',type=int,default=3)
parser.add_argument('--passes',type=int,default=5)
parser.add_argument('--output',default='build/os/sound-load.json')
args=parser.parse_args()
assert args.passes>0 and args.trials>0
data=[]
def trial(image):
    with tempfile.TemporaryDirectory() as tmp:
        wav=Path(tmp,'mix.wav')
        boot=Path(tmp,'boot.img')
        shutil.copyfile(image,boot)
        with Guest(ram=16,image=boot,wav=wav) as g:
            assert 'AC97 ready' in g.log
            for key in ('f1','f2','f3','f4','f6','f7','f8','f12','ctrl+f12','f5','spc','f4'):
                g.key(key,hold=65)
            def stats():
                return int(g.cmd('music',r'underruns (\d+)\n')[1])
            initial=stats()
            start=time.monotonic()
            timings=[]
            for _ in range(args.passes):
                t=time.monotonic()
                g.cmd('gfxbench',r'GFX frames=8 tsc=\d+\n',timeout=18)
                timings.append(round((time.monotonic()-t)*125,2))
            elapsed=time.monotonic()-start
            final=stats()
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
        with wave.open(str(wav)) as f:
            assert f.getframerate()==48000
            samples=f.getnframes()
            quiet=0
            while block:=f.readframes(480):
                if not any(block): quiet+=1
        return dict(image=image,sha256=hashlib.sha256(boot.read_bytes()).hexdigest(),
                    wall=round(elapsed,3),initial=initial,after=final,additional=final-initial,
                    exact_zero_10ms_blocks=quiet,stereo_frames=samples,
                    wall_ms_per_frame_with_serial=timings)
for i in range(args.trials):
    for image in args.images[::1 if i%2==0 else -1]:
        result=trial(image)
        print(result,flush=True)
        data.append(result)
        Path(args.output).write_text(json.dumps(data,indent=2)+'\n')
