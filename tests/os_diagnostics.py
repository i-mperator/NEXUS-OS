"""Only the compiler launched by this editor may select a source token."""
from pathlib import Path
import tempfile
import time
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

text="""// Сумма квадратов
fn square(x:u32) -> u32 {
    return x*x;
}

fn total(n:u32) -> u32 {
    let sum:u32 = 0;
    for i in 1..n+1 {
        sum = sum + square(i);
    }
    return result;
}
"""
broken='fn f()->u32 {return true;}'
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'diag.img'
    path.write_bytes(volume({'sum.nex':text,'broken.nex':broken}))
    with Guest(disk=path,ram=16) as g:
        g.move(-471,127)
        g.key('f2')
        g.key('ret')
        g.key('ctrl+ret')
        g.expect('NEXC line 11\ncolumn 12\nunknown variable')
        g.expect(f'EDITOR diagnostic sum.nex byte={text.encode().index(b"result")}\\n')
        time.sleep(.2)
        g.screenshot('build/os/diagnostic.png')
        # Typing a replacement is sufficient. No navigation or selection keys.
        for key in ('s','u','m','ctrl+ret'): g.key(key)
        g.expect('result = 385\n')
        g.key('f3')
        g.cmd('build broken.nex','expected u32')
        g.cmd('run fault 3','diagnostic requires compiler')
        g.expect(r'EXIT pid=\d+ status=0')
        assert g.log.count('EDITOR diagnostic')==1
        g.key('ctrl+ret')
        g.expect('result = 385\n')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    data=versions(path)['live'].files
    assert data['sum.nex']==text.replace('result','sum').encode()
    assert data['broken.nex']==broken.encode() and 'broken.elf' not in data
    print('PASS diagnostic: precise UTF-8 byte offset, selection, repair, compiler identity and rerun')
