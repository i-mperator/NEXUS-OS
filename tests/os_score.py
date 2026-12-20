"""One NEX song, three execution paths. Compare all chords via the Home file."""
import subprocess
import tempfile
from pathlib import Path
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

source=Path('build/sdk/examples/orbit.nex').read_text()
wasm=subprocess.check_output(['node','--input-type=module','-e',"""
import {parse} from './build/sdk/core/frontend.mjs'
import {emitWasm} from './build/sdk/core/emit.mjs'
import {readFileSync} from 'node:fs'
const tree=parse(readFileSync('build/sdk/examples/orbit.nex','utf8'))
const {score}=new WebAssembly.Instance(new WebAssembly.Module(emitWasm(tree))).exports
process.stdout.write(Buffer.from(Array.from({length:256},(_,i)=>score(i))))
"""])
def saved(slot):
    text=slot.files['orbit.nxm'].decode('ascii').splitlines()
    assert text[0]=='NXM2' and len(text)==18
    return int(text[1]),bytes.fromhex(''.join(text[2:]))

def off(g):
    g.cmd('off','POWER OFF')
    g.p.wait(timeout=4)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'song.img'
    path.write_bytes(volume({'orbit.nex':source}))
    with Guest(disk=path,ram=16) as g:
        g.key('f8')
        g.key('s')
        g.expect('HOME commit=2')
        g.cmd('snapshot start','snapshot 1 saved')
        g.cmd('build orbit.nex 128','score 256 steps  bpm 128')
        g.key('s')
        g.expect('HOME commit=4')
        off(g)
    disk=versions(path)
    assert saved(disk['1'])==(104,wasm)
    assert saved(disk['live'])==(128,wasm)
    home=Path(tmp)/'guest.nxm'
    export=Path(tmp)/'local.nxm'
    home.write_bytes(disk['live'].files['orbit.nxm'])
    subprocess.run(['./build/sdk/nexc','build/sdk/examples/orbit.nex','-o',export,'128'],check=True)
    assert home.read_bytes()==export.read_bytes()
    a,b=Path(tmp)/'guest.wav',Path(tmp)/'direct.wav'
    subprocess.run(['./build/sdk/nexc',home,'-o',a],check=True)
    subprocess.run(['./build/sdk/nexc','build/sdk/examples/orbit.nex','-o',b,'128'],check=True)
    assert a.read_bytes()==b.read_bytes()
    assert a.stat().st_size==44+4*256*(720000//128)
    with Guest(disk=path,ram=16) as g:
        assert 'MUSIC loaded bpm=128 r4 bars=16' in g.log
        g.key('f8')
        g.key('pgdn')
        g.key('ret')
        g.cmd('run orbit.elf 60','save edits in F8')
        g.key('s')
        g.expect('HOME commit=5')
        g.key('c')
        g.key('d')
        g.key('z')
        g.key('l')
        g.expect('MUSIC loaded bpm=128 r5 bars=16')
        off(g)
    expected=bytearray(wasm)
    expected[16]^=1
    assert saved(versions(path)['live'])==(128,expected)
    print('PASS score: 256 chords match kernel NEX, guest and Wasm, NXM and WAV round trips, editing and reload')
