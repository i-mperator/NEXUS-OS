"""Compile in a ring 3 NEXC, run from Home, persist across reboots."""
import subprocess
import tempfile
from pathlib import Path
from guest import Guest

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'home.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path) as g:
        g.cmd('build fib.nex 31','result = 1346269')
        g.expect('EXIT pid=2 status=0')
        g.cmd('run fib.elf 45','result = 1134903170')
        g.cmd('write test.nex fn f(x:u32)->u32{if x>2{return ((x*3)>>1)%97;}else{x=x+1;}return x;}','saved revision')
        g.cmd('build test.nex 2','result = 3')
        g.cmd('run test.elf 72','result = 11')
        g.cmd('write test.nex fn f()->u32{return 0-1;}','saved revision')
        g.cmd('build test.nex 0','result = 4294967295')
        g.cmd('write test.nex fn f()->u32{return true;}','saved revision')
        g.cmd('build test.nex','expected u32')
        g.cmd('run test.elf 1','result = 4294967295')
        g.cmd('write bad.elf important','saved revision')
        g.cmd('write bad.nex fn f()->u32{return 1;}','saved revision')
        g.cmd('build bad.nex','destination in use')
        g.cmd('run bad.elf','cannot load ELF')
        g.cmd('write spin.nex fn f()->u32{while true{}return 0;}','saved revision')
        spin=g.cmd('build spin.nex 0',r'EXEC pid=(\d+) name=spin.elf').group(1)
        g.cmd('run fib.elf 12','result = 144')
        g.cmd('kill '+spin,'stopped #'+spin)
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    with Guest(disk=path) as g:
        g.cmd('run fib.elf 46','result = 1836311903')
        g.key('f2')
        g.key('down')
        g.key('ret')
        g.key('ctrl+ret')
        g.expect('result = 55')
        g.expect(r'EXIT pid=3 status=0')
        g.screenshot('build/os/compiler.png')
        print('PASS native NEXC: editor, ELF, revisions, invalid source, preemption, cold start')
