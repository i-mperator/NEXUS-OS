"""Cross-check raw document bytes in QEMU and exercise the one-use grants."""
from pathlib import Path
import subprocess
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions


def shut(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def success(g,line):
    m=g.cmd(line,r'FILTER done=(\d+) bytes=(\d+)\n')
    g.expect(f'EXIT pid={m[1]} status=0')
    assert free(g)==base
    return int(m[2])

def function(body):
    return 'fn filter(a:buf,n:u32,b:buf,arg:u32)->u32 {'+body+'}'

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'work.img'
    sample='Привет, Ёжик!  \r\nHello из NEXUS... \t'
    data={'sample':sample,'full':'я'*4096,'empty':'','bits':b'\x00\x80\xff\x01','stats.nex':'user copy',
          'my.nex':function('write(b,8191,read(a,n-1)+arg);return 8192;'),
          'over.nex':function('return 0-1;'),
          'worst.nex':function('return put(b,8191,"Я");'),
          'wrap.nex':function('write(a,0-1,0);return 1;'),
          'check.elf':Path('build/os/fault.elf').read_bytes()}
    path.write_bytes(volume(data))
    expected={}
    with Guest(vga='none',ram=16,disk=path) as g:
        base=free(g)
        g.cmd('run fault 4','document requires a grant')
        g.expect(r'EXIT pid=\d+ status=0')
        assert free(g)==base
        g.cmd('filter stats sample','Строк 2   Слов 5   Знаков 36   Байт 48')
        g.expect(r'EXIT pid=\d+ status=0')
        g.cmd('filter caps sample stats.nex','filter: destination in use')
        g.cmd('filter tidy sample sample','filter: destination in use')
        for src in ('sample','full','empty','bits'):
            item=data[src]
            source=Path(tmp)/'input'
            source.write_bytes(item.encode() if isinstance(item,str) else item)
            for name in ('stats','tidy','caps'):
                out=name+src
                expected[out]=subprocess.check_output(['./build/sdk/nexc',f'build/sdk/examples/{name}.nex','--filter',source],timeout=5)
                assert success(g,f'filter {name} {src} {out}')==len(expected[out])
        assert expected['capsfull']=='Я'.encode()*4096
        g.cmd('build my.nex','built my.elf')
        g.cmd('run my.elf','use filter PROGRAM INPUT')
        g.expect(r'EXIT pid=\d+ status=1')
        for ext in ('nex','elf'):
            assert success(g,'filter my.'+ext+' sample raw'+ext+' 42')==8192
            expected['raw'+ext]=bytes(8191)+bytes([9+42])
        g.cmd('filter over.nex sample large','filter: output too large')
        g.expect(r'EXIT pid=\d+ status=1')
        assert free(g)==base
        for key in ('worst','wrap'):
            g.cmd('filter '+key+'.nex sample crash','fault 6 in '+key+'.nex')
            assert free(g)==base
        # The input may change while a program sleeps. Only the original
        # bytes are readable, and the destination must still be free.
        g.cmd('filter check.elf sample copy 5','document snapshot ready')
        g.cmd('write sample changed','saved revision')
        g.expect('document grant consumed')
        g.expect(r'EXIT pid=\d+ status=0')
        expected['copy']=sample.encode()
        g.cmd('filter check.elf sample race 5','document snapshot ready')
        g.cmd('write race winner','saved revision')
        g.expect('filter: destination in use')
        g.expect(r'EXIT pid=\d+ status=1')
        pid=g.cmd('filter check.elf sample stopped 5',r'FILTER start=(\d+) name=check.elf')[1]
        g.expect('document snapshot ready')
        g.cmd('kill '+pid,'KILL pid='+pid)
        assert free(g)==base
        shut(g)
    files=versions(path)['live'].files
    for name,value in expected.items():
        assert files[name]==value,name
    assert files['stats.nex']==b'user copy' and files['sample']==b'changed' and files['race']==b'winner'
    assert not {'large','crash','stopped','stats.elf','caps.elf','tidy.elf'}.intersection(files)

    original='Ночь над водой  \n\nТри огня на горизонте.  \nУ каждого свой ритм.   \n'
    path.write_bytes(volume({'night.txt':original}))
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        for key in ['f2','ret','ctrl+i']:
            g.key(key)
        g.expect('Строк 4   Слов 11')
        g.expect(r'FILTER done=\d+')
        time.sleep(.28)
        g.screenshot('build/os/statistics.png')
        g.key('ctrl+t')
        g.expect(r'FILTER done=\d+')
        g.key('ctrl+z')
        g.key('ctrl+s')
        g.expect('HOME commit=2')
        g.key('ctrl+y')
        g.key('ctrl+s')
        g.expect('HOME commit=3')
        assert free(g)==base
        shut(g)
    history=versions(path)
    assert history['live'].files['night.txt']==original.replace('  \n','\n').replace(' \n','\n').encode()
    prior=min(history['A'],history['B'],key=lambda item:item.revision)
    assert prior.revision==2 and prior.files['night.txt']==original.encode()
    path.write_bytes(volume({'file'+str(i):'a b c' for i in range(32)}))
    with Guest(disk=path,vga='none',ram=16) as g:
        base=free(g)
        assert success(g,'filter stats file1')>0
        g.cmd('filter tidy file1 out','filter: volume full')
        g.expect(r'EXIT pid=\d+ status=1')
        assert free(g)==base
        shut(g)
    print('PASS filters: RAM builds, Wasm ↔ ELF, 8 KiB, grants, races, kill, faults, undo and full Home')
