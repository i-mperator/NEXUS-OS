"""Render with the actual audio objects. Optionally compare to another built checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import platform
from statistics import median
import subprocess
import tempfile

# Both mixer implementations compare against the same captured PCM and light masks.
profiles = json.loads(Path('build/sdk/fixtures/mixer.json').read_text())['profiles']
references = {name: profiles[name]['sha256'] for name in ('orbit', 'strings', 'full', 'rest')}
frames = 960*400


def sha(data):
    return hashlib.sha256(data).hexdigest()


def drivers(tmp, before):
    builds = [('current', Path('.'))]
    if before:
        builds.insert(0, ('baseline',before))
    programs = {}
    objects = {}
    for key,root in builds:
        dest=tmp/key
        folder=root/'build/os'
        parts=[folder/'synth.o']
        if (folder/'dsp.nex.o').is_file():
            parts.append(folder/'dsp.nex.o')
        subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror','-fno-builtin','-no-pie',
                        '-I',root/'os/include','tests/synth_driver.c',*parts,'-o',dest],check=True)
        programs[key]=dest
        objects[key]={p.name:sha(p.read_bytes()) for p in parts}
    return programs,objects


def run(args,tmp):
    programs,objects=drivers(tmp,args.before)
    result={'cpu':next(s.split(':')[-1].strip() for s in Path('/proc/cpuinfo').read_text().splitlines()
                       if s.startswith('model name')),
            'kernel':platform.release(),'cc':subprocess.check_output(['gcc','--version'],text=True).splitlines()[0],
            'clock':'CLOCK_PROCESS_CPUTIME_ID','mode':'kernel objects, local x86-64, no device',
            'rate':48000, 'frames_per_run':frames,'blocks':400,
            'trials':args.trials,'repeat':args.repeat,'objects':objects,'profiles':{}}
    for index,(name,expected) in enumerate(references.items()):
        song='polar' if index==1 else 'orbit'
        file=tmp/'score'
        subprocess.run(['node','build/sdk/tools/track.mjs','build/sdk/examples/'+song+'.nex',file],check=True)
        score=file.read_bytes()
        assert len(score)==256
        reference=None
        info=result['profiles'][name]=dict(sha256=expected)
        for key,dest in programs.items():
            raw=subprocess.check_output([dest,str(index),'0'],input=score)
            assert len(raw)==3844*400
            if reference is not None and reference!=raw:
                offset=next(i for i,(a,b) in enumerate(zip(reference,raw)) if a!=b)
                raise AssertionError((name,key,'block',offset//3844,'byte',offset%3844,
                                      reference[offset:offset+12],raw[offset:offset+12]))
            assert sha(raw)==expected,(key,name,sha(raw))
            reference=raw
            info[key]={'cpu_ns':[]}
        print(name,'stereo and lights match',flush=True)
        if not args.before: continue
        for trial in range(args.trials):
            for key in list(programs)[::1 if trial%2==0 else -1]:
                ns=int(subprocess.check_output([programs[key],str(index),str(args.repeat)],input=score))
                info[key]['cpu_ns'].append(ns)
        for key in programs:
            values=[round(ns/(args.repeat*frames),3) for ns in info[key]['cpu_ns']]
            info[key]['ns_per_frame']=dict(median=median(values),min=min(values),max=max(values))
            print(name,key,info[key]['ns_per_frame'],flush=True)
    if args.before:
        args.output.write_text(json.dumps(result,indent=2)+'\n')
    print('PASS mixer: 1536000 stereo frames and 1600 light masks match the C reference')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--before',type=Path)
    parser.add_argument('--trials',type=int,default=9)
    parser.add_argument('--repeat',type=int,default=3)
    parser.add_argument('--output',type=Path,default=Path('build/os/synth-cost.json'))
    options=parser.parse_args()
    assert options.trials>=1 and 1<=options.repeat<=64
    with tempfile.TemporaryDirectory() as directory:
        run(options,Path(directory))
