"""Minimal QMP harness. No KVM, network, UI or host device passthrough."""
import codecs
import json
import os
from pathlib import Path
import re
import select
import socket
import struct
import subprocess
import tempfile
import time
import zlib


class SerialSession:
    """Serial console shared by direct QEMU tests and the packaged launcher."""
    def __init__(self, process):
        self.p = process
        self.log, self.pos = "", 0
        self.decoder = codecs.getincrementaldecoder("utf-8")(errors="replace")

    def send(self, data):
        self.p.stdin.write(data.encode())
        self.p.stdin.flush()

    def expect(self, pattern, timeout=6):
        end = time.monotonic() + timeout
        while True:
            m = re.search(pattern, self.log[self.pos:])
            if m:
                self.pos += m.end()
                return m
            if time.monotonic() >= end or 'PANIC' in self.log:
                break
            if select.select([self.p.stdout], [], [], .08)[0]:
                data = os.read(self.p.stdout.fileno(), 8192)
                if not data:
                    break
                self.log += self.decoder.decode(data).replace("\r", "")
        raise AssertionError(f"Expected {pattern!r} in serial output:\n{self.log[-2200:]}")

    def cmd(self, line, pattern="nx> ", timeout=6):
        self.send(line+"\n")
        return self.expect(pattern, timeout)


class Guest(SerialSession):
    def __init__(self, *, ram=32, disk=None, vga="std", image="build/os.img", cpu="max", rtc="localtime", wav=None,
                 home_write_bps=None):
        self.temp = tempfile.TemporaryDirectory()
        address = Path(self.temp.name) / "qmp"
        args = ["qemu-system-x86_64", "-m", f"{ram}M", "-cpu", cpu, "-accel", "tcg",
                "-rtc", f"base={rtc}", "-no-reboot", "-display", "none", "-nic", "none", "-vga", vga,
                "-drive", f"file={image},format=raw,if=ide,index=0,snapshot=on",
                "-qmp", f"unix:{address},server=on,wait=off", "-serial", "stdio"]
        if wav:
            args += ['-audiodev',f'wav,id=mix,path={wav},in.voices=0,out.frequency=48000','-device','AC97,audiodev=mix']
        if disk:
            limit = "" if home_write_bps is None else f",bps_wr={int(home_write_bps)}"
            args += ["-drive", f"file={disk},format=raw,if=ide,index=1{limit}"]
        super().__init__(subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE))
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(4)
        try:
            self.expect("READY")
            self.sock.connect(str(address))
            self.f = self.sock.makefile('rb')
            json.loads(self.f.readline())
            self.call("qmp_capabilities")
        except BaseException:
            self.close()
            raise

    def close(self):
        if self.p.poll() is None:
            self.p.kill()
        self.p.wait(timeout=4)
        self.p.stdout.close()
        self.p.stdin.close()
        if hasattr(self, "f"):
            self.f.close()
        self.sock.close()
        self.temp.cleanup()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def call(self, cmd, **args):
        self.sock.sendall(json.dumps({"execute": cmd, "arguments": args}).encode() + b"\n")
        while True:
            data = json.loads(self.f.readline())
            if "return" in data:
                return data["return"]
            if "error" in data:
                raise RuntimeError(data)

    def filter_pid(self, name):
        """Serial chunks may split a multi-digit PID. Wait for the complete line."""
        return self.expect(r'filter ' + re.escape(name) + r'  pid (\d+)\n')[1]

    def build_to_fault(self, source, argument, pattern):
        """Wait for *both* independent processes before sampling memory."""
        compiler=self.cmd(f'build {source} {argument}',r'EXEC pid=(\d+) name=nexc frames=')[1]
        start=self.pos
        self.expect(pattern)
        done=f'EXIT pid={compiler} status=0'
        if done not in self.log[start:self.pos]:
            self.expect(done)

    def key(self, code, hold=30):
        self.call("send-key",keys=[{"type":"qcode","data":x} for x in code.split("+")],
                  **{"hold-time":hold})
        time.sleep(hold/1000+.035)

    def screenshot(self, path):
        tmp = Path(self.temp.name)/"screen.ppm"
        self.call("screendump", filename=str(tmp))
        with tmp.open("rb") as f:
            assert f.readline().strip()==b"P6"
            w,h=map(int,f.readline().split())
            assert f.readline().strip()==b"255"
            rows=b"".join(b"\0"+f.read(3*w) for _ in range(h))
        def chunk(name,data):
            return struct.pack(">I",len(data))+name+data+struct.pack(">I",zlib.crc32(name+data))
        header=struct.pack(">IIBBBBB",w,h,8,2,0,0,0)
        Path(path).write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",header)
                               +chunk(b"IDAT",zlib.compress(rows))+chunk(b"IEND",b""))
        return w,h

    def move(self, dx, dy):
        for axis, delta in [('x',dx),('y',dy)]:
            while delta:
                v=max(-110,min(delta,110))
                self.call('input-send-event',events=[
                    dict(type='rel',data=dict(axis=axis,value=v))])
                delta-=v
                time.sleep(.025)
        time.sleep(.07)

    def button(self, down):
        self.call('input-send-event',events=[
            dict(type='btn',data=dict(button='left',down=down))])
        time.sleep(.09)

    def click(self):
        self.button(True)
        self.button(False)
