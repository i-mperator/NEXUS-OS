"""Time a fixed desktop redraw using TCG. Keep each sample, including the first."""
from guest import Guest
import json
from pathlib import Path
import statistics
import time

def bench(name,image):
    with Guest(image=image,rtc="2026-12-20T03:01:00") as g:
        g.key('f2',60)
        g.key('f4',60)
        g.key('f3',60)
        time.sleep(.5)
        # Keep a static pair of overlapping windows without time-dependent content.
        g.key('esc',60)
        g.key('esc',60)
        g.key('f3',60)
        time.sleep(.45)
        g.screenshot(f'build/os/gfx-{name}.png')
        samples=[]
        for i in range(8):
            start=time.perf_counter_ns()
            tsc=int(g.cmd("gfxbench",r"GFX frames=8 tsc=(\d+)\n",timeout=30).group(1))
            elapsed=time.perf_counter_ns()-start
            samples.append(dict(tsc=tsc,elapsed_ns=elapsed))
            time.sleep(.14)
    median=statistics.median(s['elapsed_ns'] for s in samples[1:])/8e6
    print(name,round(median,2),'ms/frame',flush=True)
    return dict(name=name,ms_per_frame=median,samples=samples)

if __name__=='__main__':
    import sys
    name=sys.argv[1]
    result=bench(name,sys.argv[2] if len(sys.argv)>2 else 'build/os.img')
    Path('build/os/'+name+'.json').write_text(json.dumps(result,indent=2))
