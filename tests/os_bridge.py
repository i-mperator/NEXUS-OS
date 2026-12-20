"""Round-trip real guest ELF and text through a freshly unpacked kit."""
from pathlib import Path
import tempfile
import os
import shutil
import select
import wave
import time
import subprocess
from zipfile import ZipFile
from guest import Guest

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)/'NEXUS'
    with ZipFile('build/NEXUS-OS.zip') as archive:
        assert not any('/local/' in k for k in archive.namelist())
        assert (archive.getinfo('NEXUS/nexus').external_attr>>16)&0o111
        for path in ('build/Vitrazh.html','build/NEXUS-Home.html','build/NEXUS-Lake.gif','build/home.nxv',
                     'os/dsp.nex','examples/haven.nex','examples/homeward.nex'):
            source='build/sdk/profiles/dsp.nex' if path=='os/dsp.nex' else path
            assert archive.read('NEXUS/'+path)==Path(source).read_bytes()
        archive.extractall(tmp)
    (root/'nexus').chmod(0o755)
    (root/'local').mkdir()
    disk=root/'local'/'orion.img'
    disk.write_bytes((root/'build'/'home-default.img').read_bytes())
    def execute(*args,ok=True):
        result=subprocess.run(args,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                              timeout=10,text=True)
        assert (result.returncode==0)==ok,(args,result.stdout)
        return result.stdout
    def host(*args,**kwargs):
        return execute('python3','tools/home.py',*args,**kwargs)
    with Guest(disk=disk,image=root/'build'/'os.img',vga='none') as g:
        g.cmd('build fib.nex 31','result = 1346269')
        g.cmd('snapshot orbit','snapshot 1 saved')
        g.cmd('rm fib.elf','saved revision')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    baseline=disk.read_bytes()
    assert 'fib.elf' not in host('list',disk)
    assert 'fib.elf' in host('list',disk,'--slot','B')
    host('unpack',disk,'export','--slot','1')
    assert (root/'export'/'fib.elf').read_bytes().startswith(b'\x7fELF')
    host('unpack',disk,'export',ok=False)
    host('pack','export',disk,ok=False)
    assert disk.read_bytes()==baseline
    (root/'export'/'rus.txt').write_text('Сигнал')
    host('pack','export','local/test.img')
    out=host('list','local/test.img')
    assert 'rus.txt' in out and 'fib.elf' in out
    with Guest(disk=root/'local'/'test.img',image=root/'build'/'os.img',vga='none') as g:
        g.cmd('run fib.elf 10','result = 55')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    (root/'export'/'link').symlink_to('fib.nex')
    host('pack','export','bad.img',ok=False)
    assert not (root/'bad.img').exists()
    disk.write_bytes(b'X'*4096+baseline[4096:])
    host('list',disk,ok=False)
    host('unpack',disk,'recovered','--slot','1')
    assert (root/'recovered'/'fib.elf').read_bytes()==(root/'export'/'fib.elf').read_bytes()
    execute('./nexus','--home','../bad.img',ok=False)
    execute('./nexus','--home','missing.img',ok=False)
    execute('./nexus','--home','test.img','--demo',ok=False)
    # The binary kit should boot on a host without Node, Make or a compiler.
    runtime = Path(tmp) / 'runtime'
    runtime.mkdir()
    for name in ('dirname', 'qemu-system-x86_64', 'mkdir', 'mktemp'):
        (runtime / name).symlink_to(shutil.which(name))
    def start(mode):
        with subprocess.Popen(['./nexus','--serial','--demo',mode],cwd=root,env={**os.environ,'PATH':str(runtime)},
                              stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as p:
            try:
                status=b''
                end=time.monotonic()+10
                while b'READY' not in status and p.poll() is None and time.monotonic()<end:
                    if select.select([p.stdout],[],[],.15)[0]: status+=os.read(p.stdout.fileno(),4096)
                assert b'READY' in status,status
                time.sleep(.45)
                tail=p.communicate(b'off\n',timeout=6)[0]
                assert p.returncode==0 and b'POWER OFF' in tail,tail
                return status
            finally:
                if p.poll() is None: p.kill()
    assert b'MUSIC playing' not in start('--silent')
    assert b'MUSIC playing' in start('--record')
    capture,=(root/'local').glob('orbit-*.wav')
    with wave.open(str(capture)) as f:
        assert f.getframerate()==48000 and any(f.readframes(9600))
    assert not (root/'local'/'home.img').exists()
    print('PASS portable kit: binary round trip, offline snapshot recovery, existing user files preserved')
