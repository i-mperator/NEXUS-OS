"""Feed the same NEX text into the guest compiler and the host Wasm backend."""
from pathlib import Path
import tempfile
import subprocess
from guest import Guest

native='build/os/kernel.elf'
symbols=subprocess.check_output(['nm',native],text=True).splitlines()
addr=next(int(s.split()[0],16) for s in symbols if s.endswith(' field'))
wasm=subprocess.check_output(['node','--input-type=module','-e',"""
import {readFileSync as file} from 'node:fs'
import {renderNex,rasterTree} from './build/sdk/core/raster.mjs'
process.stdout.write(renderNex(rasterTree(file('build/sdk/examples/lens.nex','utf8'))))
"""])
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'home.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path) as g:
        def compare():
            dump=Path(tmp)/'frame.bin'
            g.call('pmemsave',val=addr,size=61440,filename=str(dump))
            assert dump.read_bytes()==wasm
        g.cmd('build lens.nex 1','frame 320x192  EA7B1E84')
        compare()
        g.key('r')
        g.expect('ECHO 0 ',timeout=20)
        g.key('f')
        g.expect('ECHO 120 EA7B1E84',timeout=20)
        compare()
        print('PASS 61,440 bytes match across OS-native compiler, ECHO replay and Wasm')
