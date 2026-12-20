"""Use real keys and mouse to work on a multi-file NEX draft at 16 MiB."""
from pathlib import Path
import re
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

def keys(sequence):
    for k in sequence.split():
        g.key(k)

def shot(name):
    time.sleep(.2)
    assert g.screenshot('build/os/'+name+'.png')==(1024,768)

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0
    assert 'PANIC' not in g.log and not re.search(r'fault \d+ in ',g.log),g.log[-1100:]

main='// Путь домой\nuse "vector.nex";\nfn run(n:u32)->u32 {\n    return rise(n)+1;\n}\n'
vector='use "stars.nex";\n\nfn rise(n:u32)->u32 {\n    return star(n)*2;\n}\n'
stars='// Яркость звезды\nfn star(n:u32)->u32 {\n    return value+1;\n}\n'
project={'main.nex':main,'vector.nex':vector,'stars.nex':stars}
rtc='2026-12-20T19:11:00'
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'tabs.img'
    path.write_bytes(volume(project))
    with Guest(ram=16,disk=path,rtc=rtc) as g:
        g.move(-469,190)
        base=free(g)
        keys('f2 ret ctrl+end spc ctrl+r')
        g.expect('EDITOR module=stars.nex line=3 column=12 byte=64')
        g.expect('SKETCH diagnostic offset=28')
        keys('ctrl+j')
        g.expect('TAB store=main.nex pages=1 edits=1 dirty=1')
        g.expect('EDITOR diagnostic stars.nex byte=64')
        shot('tabs-jump')
        keys('n ctrl+tab ctrl+r')
        g.expect('TAB active=main.nex count=2 dirty=1 cursor=28 anchor=38')
        g.expect('slot=2 name=stars.nex rev=0')
        g.expect('SKETCH number=23\n')
        assert 'HOME commit=' not in g.log
        # A terminal build cannot see a sibling's draft.
        g.cmd('build main.nex 7','unknown variable')
        g.expect(r'EXIT pid=\d+ status=1')
        # Restore the original text from one undo step. Restore the
        # replacement using the redo tail after two more tab switches.
        keys('ctrl+shift+tab ctrl+z ctrl+tab ctrl+r')
        g.expect('EDITOR module=stars.nex line=3 column=12 byte=64')
        keys('ctrl+j ctrl+y ctrl+tab ctrl+r')
        g.expect('SKETCH number=23\n')
        shot('tabs')
        assert 'HOME commit=' not in g.log
        keys('ctrl+ret')
        g.expect('module has unsaved edits')
        g.expect('EDITOR module=vector.nex line=1 column=6 byte=5')
        keys('ctrl+j ctrl+j')
        g.expect('TAB open=vector.nex count=3')
        g.expect('TAB active=stars.nex count=3 dirty=1')
        keys('ctrl+s ctrl+w ctrl+r')
        g.expect('TAB active=main.nex count=2 dirty=0')
        g.expect('SKETCH number=23\n')
        keys('ctrl+tab ctrl+w ctrl+ret')
        g.expect('TAB active=main.nex count=1')
        g.expect('result = 23\n')
        g.expect(r'EXIT pid=\d+ status=0')
        assert free(g)==base
        shut()
    files=versions(path)['live'].files
    assert files['main.nex']==(main+' ').encode()
    assert files['vector.nex']==vector.encode() and files['stars.nex']==stars.replace('value','n').encode()
    assert set(files)==set(project)|{'main.elf'}

    # Make a missing module in RAM from clipboard contents. Follow the
    # import, return to its parent, restore and close with the pointer.
    code='fn twice(n:u32)->u32{return n*2;}'
    files={'two.nex':'use "new.nex";\nfn run(n:u32)->u32{return twice(n);}', 'code.txt':code}
    path.write_bytes(volume(files))
    with Guest(ram=16,disk=path,rtc=rtc) as g:
        base=free(g)
        keys('f2 down ret ctrl+a ctrl+c f2 home ret')
        g.move(670-512,601-384)
        g.click()
        g.expect('TAB open=new.nex count=2 bytes=0')
        keys('ctrl+v ctrl+w')
        g.move(371-670,260-601)
        g.click()
        g.expect('TAB store=new.nex pages=1 edits=1 dirty=1')
        keys('ctrl+r')
        g.expect('SKETCH number=20\n')
        assert 'HOME commit=' not in g.log
        keys('ctrl+shift+r')
        g.move(531-371,0)
        g.click()
        g.expect('TAB active=new.nex count=2 dirty=1 cursor=33 anchor=33')
        keys('ctrl+s')
        g.expect('HOME commit=2')
        g.move(903-531,0)
        g.click()
        g.expect('TAB active=two.nex count=1 dirty=0')
        assert free(g)==base
        shut()
    assert versions(path)['live'].files['new.nex']==code.encode()

    # A stale diagnostic cannot silently select a replacement. A binary
    # dependency, even one containing a valid ELF, cannot run here.
    elf=Path('build/os/fib.elf').read_bytes()
    path.write_bytes(volume({**project,'trap.nex':'use "payload.nex";','payload.nex':elf}))
    with Guest(ram=16,disk=path,rtc=rtc) as g:
        base=free(g)
        keys('f2 ret ctrl+r')
        g.expect('EDITOR module=stars.nex')
        g.cmd('write stars.nex fn star(n:u32)->u32{return 8;}','saved revision')
        keys('ctrl+j ctrl+r')
        g.expect('SKETCH number=17\n')
        assert 'TAB open=stars.nex' not in g.log
        keys('ctrl+shift+r f2 end up ret ctrl+j f2 end ctrl+ret')
        g.expect('TAB open=trap.nex')
        keys('f3 ctrl+end spc')
        g.cmd('rm trap.nex','saved revision')
        g.cmd('mv payload.nex trap.nex','saved revision')
        keys('ctrl+d ctrl+shift+s x ret')
        g.expect('HOME commit=5')
        assert 'name=payload.nex' not in g.log and 'name=trap.nex' not in g.log
        assert 'TAB open=payload.nex' not in g.log and free(g)==base
        shut()
    files=versions(path)['live'].files
    assert files['trap.nex']==elf and files['x']==b'use "payload.nex"; '

    # One 8 KiB selection, its complete undo bytes, and eight tabs.
    # Opening a tenth document must neither allocate nor replace a tab.
    names={f'doc{i}.txt':str(i) for i in range(10)}
    names['doc0.txt']='я'*4096
    path.write_bytes(volume(names))
    with Guest(ram=16,disk=path,rtc=rtc) as g:
        base=free(g)
        keys('f2 ret ctrl+a ctrl+x')
        for i in range(1,9):
            keys('f2 down ctrl+ret')
            g.expect(f'TAB open=doc{i}.txt count={i+1}')
        assert 'TAB store=doc0.txt pages=5 edits=1 dirty=1' in g.log
        assert free(g)==base-12
        keys('f2 down ctrl+ret f3 ctrl+tab')
        g.expect('TAB active=doc0.txt count=9 dirty=1')
        assert 'TAB open=doc9.txt' not in g.log
        assert free(g)==base-8
        keys('ctrl+z ctrl+tab ctrl+shift+tab ctrl+y ctrl+tab ctrl+shift+tab ctrl+z ctrl+s')
        g.expect('HOME commit=2')
        keys('ctrl+tab '+'ctrl+w '*8)
        g.expect('TAB active=doc8.txt count=1 dirty=0')
        assert free(g)==base
        shut()
    assert versions(path)['live'].files=={k:v.encode() for k,v in names.items()}
    print('PASS tabs: draft imports, corrections, disk isolation, mouse, stale links, text-only opens, 9 tabs, 8 KiB undo')
