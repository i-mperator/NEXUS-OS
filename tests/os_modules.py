"""NEX projects from isolated Home media, including in-flight edit races."""
from pathlib import Path
import re
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0
    assert 'PANIC' not in g.log and not re.search(r'fault \d+ in ',g.log),g.log[-800:]

def keys(sequence):
    for k in sequence.split():
        g.key(k)

def bad(name,message):
    pid=g.cmd('build '+name+'.nex',r'EXEC pid=(\d+) name=nexc')[1]
    g.expect(message)
    g.expect('EXIT pid='+pid+' status=1')
    assert free(g)==base

def hold(pid):
    # Do this after receiving the snapshot, not just after spawning.
    g.send('build main.nex\n')
    g.expect(f'MODULE pid={pid} slot=1')
    g.cmd(f'pause {pid}',f'PAUSE pid={pid}\n')

root='fn main(x:u32)->u32{return x;}'
app='// проект\n use // перенос\n"left.nex" ; use "right.nex";use"left.nex";\n'+\
    'const Step:u32=Offset+1;fn run(i:u32)->u32{return left(i)+right(i)+Step;}'
files={
    'main.nex':app,
    'left.nex':'use "base.nex";const Offset:u32=Size*2;fn left(i:u32)->u32{return base(i)+Offset;}',
    'right.nex':'use "base.nex";struct Pos {x:i32,y:i32}fn right(i:u32)->u32{return base(i)+sizeof(Pos);}',
    'base.nex':'struct Star {id:u16, visible:bool}const Size:u32=sizeof(Star);fn base(i:u32)->u32{return 3*i;}',
    'flat.nex':'struct Star {id:u16,visible:bool} struct Pos {x:i32,y:i32}'+
        'const Size:u32=sizeof(Star);const Offset:u32=Size*2;const Step:u32=Offset+1;'+
        'fn base(i:u32)->u32{return 3*i;} fn left(i:u32)->u32{return base(i)+Offset;}'+
        'fn right(i:u32)->u32{return base(i)+sizeof(Pos);} fn run(i:u32)->u32{return left(i)+right(i)+Step;}',
}
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'modules.img'
    path.write_bytes(volume(files))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        g.cmd('build main.nex 4','result = 45\n')
        g.expect('EXIT pid=2 status=0')
        modules=re.findall(r'MODULE pid=1 slot=\d name=(\S+)',g.log)
        assert modules==['left.nex','base.nex','right.nex'],modules
        g.cmd('build flat.nex 4','result = 45\n')
        g.expect('EXIT pid=4 status=0')
        assert base==free(g)
        g.cmd('run fault 3','diagnostic requires compiler')
        g.expect('EXIT pid=5 status=0')
        assert base==free(g)
        shut()
    result=versions(path)['live'].files
    assert result['main.elf']==result['flat.elf'] and len(result['main.elf'])==329
    assert all(result[n]==v.encode() for n,v in files.items())

    sizes=[4095,4096,4097,8191,8192,0,1,4000]
    inputs={f'{i}.nex':b' '*size for i,size in enumerate(sizes)}
    imports=''.join(f'use "{i}.nex";' for i in range(8))
    inputs['all.nex']=(imports*2+'fn use(use:u32)->u32{return use+7;}').ljust(8192)
    inputs['many.nex']=imports+'use "9.nex";'+root
    inputs['none.nex']='use "all.nex";'
    path.write_bytes(volume(inputs))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        frames=int(g.cmd('build all.nex 3',r'EXEC pid=1 name=nexc frames=(\d+) cpl=')[1])
        frames+=2 # 8192 root bytes and an unmapped guard page
        for i,size in enumerate(sizes):
            frames+=(size+4095)//4096
            g.expect(f'MODULE pid=1 slot={i+1} name={i}.nex rev=1 bytes={size} frames={frames}\n')
        g.expect('result = 10\n')
        g.expect('EXIT pid=2 status=0')
        assert free(g)==base
        bad('many','limit of 8 modules')
        bad('none','limit of 8 modules')
        shut()

    # No lexer lookahead may reach outside a file even on malformed
    # contents ending at the last byte before an unmapped guard page.
    endings=['/', '0x','fn','"', '"a\\', '"\\x3', '"\\x', '!=', '123', '//']
    broken={f'end{i}.nex':s.rjust(4096 if i%2 else 8192) for i,s in enumerate(endings)}
    path.write_bytes(volume(broken))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        for i in range(len(endings)): bad('end'+str(i),'NEXC line 1')
        shut()

    use='use "a.nex";'
    invalid={
        'bad.nex':use+root,'a.nex':'use "b.nex";','b.nex':'// кириллица\nfn f()->u32{\n return missing;\n}',
        'self.nex':'use "self.nex";'+root,
        'absent.nex':'use "missing.nex";'+root,'rom.nex':'use "@missing.nex";'+root,
        'loop.nex':'use "c.nex";'+root, 'c.nex':'use "d.nex";','d.nex':'use "c.nex";',
        'order.nex':root+use,'duplicate.nex':'use "p.nex";const f:u32=1;'+root,
        'p.nex':'fn f()->u32{return 0;}','record.nex':'use "p.nex";struct f {x:u32}'+root,
        'binary.nex':'use "raw.nex";'+root,'raw.nex':b'//\x00',
        'empty.nex':'use "p.nex";'
    }
    bad_names=['../a.nex','sub/b.nex','a\\x2enex','a.NEX','a.txt','.a.nex','@.nex','a b.nex',
               'м.nex','@@a.nex','x'*20+'.nex']
    for i,name in enumerate(bad_names): invalid[f'x{i}.nex']='use "'+name+'";'+root
    path.write_bytes(volume(invalid))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        bad('bad','b.nex\nNEXC line 3\ncolumn 9\nunknown variable')
        bad('absent','NEXC line 1\ncolumn 6\nmodule unavailable')
        bad('rom','module unavailable')
        bad('loop','d.nex\nNEXC line 1\ncolumn 6\nmodule cycle')
        bad('self','module cycle')
        bad('order','imports must precede declarations')
        bad('duplicate','duplicate constant')
        bad('record','duplicate or reserved record name')
        bad('binary','raw.nex\nNEXC line 1\ncolumn 3\nunexpected null byte')
        bad('empty','expected fn')
        for i in range(len(bad_names)): bad('x'+str(i),'expected a simple .nex module name')
        shut()
    assert versions(path)['live'].files.keys()==invalid.keys()

    # The same bytes saved again have a different revision. Interleaving
    # a write to an unrelated document must leave the build valid.
    seed='use "seed.nex";'
    slow={'main.nex':seed+'use "deep.nex";fn f(i:u32)->u32{return i+A;}',
          'seed.nex':'const A:u32=17;', 'deep.nex':seed*512}
    path.write_bytes(volume(slow))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        hold(1)
        g.cmd('write seed.nex const A:u32=17;','saved revision')
        g.cmd('resume 1','build: module changed')
        g.expect('EXIT pid=1 status=1')
        assert free(g)==base
        hold(2)
        g.cmd('kill 2','KILL pid=2')
        assert free(g)==base
        hold(3)
        g.cmd('write unrelated saved','saved revision')
        g.cmd('resume 3','built main.elf')
        g.expect('EXIT pid=3 status=0')
        g.cmd('run main.elf 25','result = 42\n')
        g.expect('EXIT pid=4 status=0')
        assert free(g)==base
        shut()

    # A draft can import without changing Home. Both the explicit
    # build and the in-memory preview keep the nested location.
    path.write_bytes(volume({k:invalid[k] for k in ('bad.nex','a.nex','b.nex')}))
    with Guest(ram=16,disk=path) as g:
        g.move(-466,182)
        base=free(g)
        keys('f2 ret ctrl+ret')
        marker=invalid['b.nex'].encode().index(b'missing')
        g.expect(f'EDITOR module=b.nex line=3 column=9 byte={marker}')
        g.expect('EDITOR diagnostic bad.nex byte=5')
        keys('ctrl+r')
        g.expect(f'EDITOR module=b.nex line=3 column=9 byte={marker}')
        g.expect('SKETCH diagnostic offset=5')
        time.sleep(.15)
        g.screenshot('build/os/module-error.png')
        g.cmd('write b.nex fn f()->u32{return 17;}','saved revision')
        keys('ctrl+r')
        g.expect('SKETCH number=10\n')
        keys('ctrl+shift+r')
        g.expect('SKETCH closed')
        assert free(g)==base
        shut()
    result=versions(path)['live'].files
    assert result['bad.nex']==invalid['bad.nex'].encode() and 'bad.elf' not in result
    print('PASS modules: native ELF identity, 8 imports, page boundaries, cycles, nested errors, races, drafts')
