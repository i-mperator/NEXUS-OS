"""Check actual guest RAM and PS/2 control over QMP, with finite deadlines."""
import json
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

image = Path(sys.argv[1] if len(sys.argv)>1 else 'build/nexus.img')
expected = Path(sys.argv[2] if len(sys.argv)>2 else 'build/target.bin').read_bytes()
seed = image.read_bytes()[65*512+24:65*512+24+61440]

def run(directory):
    root = Path(directory)
    serial = root/'serial.txt'
    address = root/'qmp'
    p = subprocess.Popen(['qemu-system-x86_64','-m','32M','-accel','tcg','-no-reboot',
        '-drive',f'file={image},format=raw,if=ide,snapshot=on','-nic','none','-display','none',
        '-qmp',f'unix:{address},server=on,wait=off','-serial',f'file:{serial}'])
    try:
        def wait_for(message):
            start = time.monotonic()
            while time.monotonic()-start < 20:
                output = serial.read_text() if serial.exists() else ''
                if message in output:
                    print(output.strip().splitlines()[-1],flush=True)
                    return
                if 'FAIL' in output or p.poll() is not None:
                    raise RuntimeError(f'guest failure: {output}')
                time.sleep(.04)
            raise TimeoutError(f'no {message} in {output}')
        wait_for('LETTER ' if len(sys.argv)>3 else 'FOCUS ')
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(4)
            sock.connect(str(address))
            f = sock.makefile('rb')
            json.loads(f.readline())
            def call(name, **args):
                sock.sendall(json.dumps(dict(execute=name,arguments=args)).encode()+b'\n')
                while True:
                    r=json.loads(f.readline())
                    if 'error' in r:
                        raise RuntimeError(r)
                    if 'return' in r:
                        return r['return']
            call('qmp_capabilities')
            def verify(data):
                call('pmemsave',val=0x30000,size=61440,filename=str(root/'ram.bin'))
                if (root/'ram.bin').read_bytes()!=data:
                    raise AssertionError('guest RAM mismatch')
            if len(sys.argv)>3:
                verify(Path(sys.argv[3]).read_bytes())
                wait_for('FOCUS ')
            verify(expected)
            call('screendump',filename=str(Path('build/guest.ppm').absolute()))
            call('send-key',keys=[dict(type='qcode',data='r')])
            wait_for('REWIND ')
            verify(seed)
            call('quit')
            p.wait(timeout=3)
            print('PASS: all 61440 bytes at both endpoints')
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()

with tempfile.TemporaryDirectory() as directory:
    run(directory)
