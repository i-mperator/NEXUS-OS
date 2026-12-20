"""Exercise the calculator through its guest terminal, Home, workshop and NEXC."""
from pathlib import Path
import tempfile
import re
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

def shut(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def done(g,n):
    pid=g.expect(r'FILTER done=(\d+) bytes='+str(n)+r'\n')[1]
    g.expect('EXIT pid='+pid+' status=0')
    assert free(g)==base

def keys(g,seq):
    for k in seq.split():
        g.key(k)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'calc.img'
    source=Path('build/sdk/examples/calc.nex').read_bytes()
    # A hostile program named calc.nex must not claim the builtin's arguments.
    impostor=b'fn filter(p:buf,n:u32,q:buf)->u32 {while true {}return 0;}'
    files={'calc.nex':impostor,'math.nex':source,'large':'1+'*4095+'1 ',
           'deep':'('*256+'5'+')'*256,'over':'('*257+'5'+')'*257}
    path.write_bytes(volume(files))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        g.cmd('calc','usage: calc EXPRESSION')
        cases=[('0xff+ 0b11 * (8 - 2)',273),('-(1+2)*4',-12),('10 - 9 - 8',-7),
               ('0xffffffff',-1),('6+-3*--2',0),('10 / -3',-3),('-10 % -3',-1),
               ('0x80000000/-1',-2147483648),('0/0','Деление на ноль'),
               ('3%(4-4)','Деление на ноль'),('3 + ()','Нужно число'),
               ('0x100000000','Число больше 32 бит'),('(1+1','Не закрыта скобка')]
        for trial,(expr,expected) in enumerate(cases):
            start=g.pos
            g.cmd('calc '+expr,r'(?:\n|nx> )'+re.escape(str(expected))+r'\n')
            done(g,len(str(expected).encode()))
            recent=g.log[start:g.pos]
            assert recent.count(' name=nexc frames=')==int(trial==0),recent
            assert recent.count(' name=calc.nex frames=')==1,recent
            assert ('FILTER cached=' in recent)==bool(trial),recent
        # A local filter with identical key text cannot borrow or replace
        # the ROM entry. Stop its spin and rerun the builtin.
        compiler=g.cmd('filter calc.nex deep',r'FILTER start=(\d+) name=calc.nex')[1]
        worker=g.filter_pid('calc.nex')
        g.expect('EXIT pid='+compiler+' status=0')
        g.cmd('kill '+worker,'KILL pid='+worker)
        assert free(g)==base
        g.cmd('calc 11*11',r'FILTER cached=\d+ name=calc.nex')
        g.expect(r'(?:\n|nx> )121\n')
        done(g,3)
        g.cmd('filter tidy deep','FILTER start=')
        done(g,len(files['deep']))
        g.cmd('calc 13*13',r'EXEC pid=\d+ name=nexc frames=')
        g.expect(r'\n169\n')
        done(g,3)
        g.cmd('build math.nex','built math.elf')
        g.expect(r'EXIT pid=\d+ status=0')
        answers={'deep':b'5','over':'Слишком много скобок'.encode(),'large':b'4096'}
        for name,value in answers.items():
            g.cmd('filter math.elf '+name+' '+name+'.txt','FILTER start=')
            done(g,len(value))
        shut(g)
    disk=versions(path)['live'].files
    for name,value in answers.items():
        assert disk[name+'.txt']==value
    assert disk['calc.nex']==impostor
    print('guest calculator:',len(source),'source bytes,',len(disk['math.elf']),'ELF bytes')
    path.write_bytes(volume({'input.txt':'0xFF + 3 * (8 - 2)'}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        keys(g,'f12 tab down down down ret')
        done(g,3)
        g.move(-464,0)
        time.sleep(.15)
        g.screenshot('build/os/calculator.png')
        keys(g,'s ret')
        g.expect('HOME commit=2')
        keys(g,'e ctrl+s')
        g.expect('HOME commit=3')
        shut(g)
    disk=versions(path)['live'].files
    assert disk['calc1.txt']==b'273' and disk['calc.nex']==source
    print('PASS calculator: isolated builtin, home executable, workshop, limits and syntax errors')
