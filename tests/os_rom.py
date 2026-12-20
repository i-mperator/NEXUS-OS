"""Inject bit flips into copies of independent read-only disk resources."""
from pathlib import Path
import tempfile
import re
import zlib
from guest import Guest

index=Path('build/os/rom.inc').read_text()
lba={name:int(sector) for name,sector in re.findall(r'\{"([^"]+)",ROM_\w+,(\d+),',index)}
raw=Path('build/os.img').read_bytes()

def free(g):
    return int(g.cmd('mem',r'free (\d+) /').group(1))

with tempfile.TemporaryDirectory() as tmp:
    image=Path(tmp)/'rom.img'
    for name in ('fib','atlas.bin','signal.echo','home.nxv'):
        data=bytearray(raw)
        data[lba[name]*512+26]^=0x40
        if name=='home.nxv':
            start=lba[name]*512
            end=start+Path('build/home.nxv').stat().st_size
            data[end-4:end]=zlib.crc32(data[start:end-4]).to_bytes(4,'little')
            assert zlib.crc32(data[start:end])==zlib.crc32(raw[start:end])
        image.write_bytes(data)
        with Guest(image=image,ram=16) as g:
            base=free(g)
            if name=='fib':
                g.cmd('run fib 9','ROM unreadable fib')
                g.expect('cannot load ELF')
                g.cmd('run ticker 1','timer done')
                g.expect('EXIT .*status=0')
            elif name=='atlas.bin':
                assert 'missing font, serial only' in g.log
                g.cmd('run fib 10','fib = 55')
                g.expect('EXIT .*status=0')
            elif name=='home.nxv':
                g.cmd('card','ROM unreadable home.nxv')
                g.expect('cannot open postcard')
            else:
                g.key('f5')
                g.expect('ROM unreadable signal.echo')
                g.key('esc')
                g.cmd('run fib 10','fib = 55')
                g.expect('EXIT .*status=0')
            assert free(g)==base
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
        assert image.read_bytes()==data
    print('PASS read-only resources: per-file checks, serial recovery, no lost pages')
