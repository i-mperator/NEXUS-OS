"""Measure built ELF files on disk for fixed NEX sources across guest images."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import sys
import tempfile
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs='*',type=Path,default=[Path('build/os.img')])
parser.add_argument('--out',type=Path,default=Path('build/os/code-size.json'))
args=parser.parse_args()
names=['fib','lens','eclipse','dunes','orbit','polar','rain']
files={n+'.nex':Path('examples' if n == 'dunes' else 'build/sdk/examples',n+'.nex').read_bytes() for n in names}
def digest(data):
    return hashlib.sha256(data).hexdigest()

def compile_set(image):
    with tempfile.TemporaryDirectory() as tmp:
        disk=Path(tmp)/'home.img'
        disk.write_bytes(volume(files))
        sizes={}
        with Guest(image=image,ram=16,vga='none',disk=disk) as g:
            for n in names:
                target=n+'.elf'
                size=g.cmd('build '+n+'.nex','built '+re.escape(target)+r' \((\d+) bytes\)')
                g.expect(r'EXIT pid=\d+ status=0')
                sizes[target]=int(size.group(1))
            g.cmd('off','POWER OFF')
            assert g.p.wait(timeout=4)==0
        actual=versions(disk)['live'].files
        for path,source in files.items():
            assert actual[path]==source
        for path,size in sizes.items():
            assert actual[path].startswith(b'\x7fELF') and len(actual[path])==size
        print(image,sizes,'Total',sum(sizes.values()),flush=True)
        return dict(image_sha256=digest(image.read_bytes()),sizes=sizes,total=sum(sizes.values()))

stats=dict(sources={k:digest(v) for k,v in files.items()},results=[compile_set(i) for i in args.images])
args.out.write_text(json.dumps(stats,indent=2)+'\n')
