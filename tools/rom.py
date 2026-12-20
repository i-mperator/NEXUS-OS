"""Pack read-only PC disk resources. Only the kernel holds the checked index."""
import json
import re
import sys
import zlib
from pathlib import Path
from sdk import load_lock, STAGE, verify

START=1024
LIMIT=16384
files=[]
names=set()
buf=bytearray()
# The SDK role survives relocation. Only verified manifest entries become library files.
def resources(arguments):
    if arguments.count('--sdk-libraries') != 1:
        raise ValueError('Expected exactly one SDK library group')
    _, data = verify(STAGE, load_lock())
    manifest = json.loads(data['sdk.json'])
    for item in arguments:
        if item == '--sdk-libraries':
            for name, info in sorted(manifest['files'].items()):
                if info['role'] == 'library':
                    yield STAGE / name, True, data[name]
        else:
            yield Path(item), False, None


for path, library, verified in resources(sys.argv[1:]):
    f=str(path)
    if path.is_symlink() or not path.is_file():
        raise ValueError(f)
    kind={'.nex':'SOURCE','.elf':'PROGRAM','.bin':'DATA','.echo':'DATA','.sky':'DATA','.nxv':'CARD'}[path.suffix]
    if library: kind='LIBRARY'
    name=path.stem if kind=='PROGRAM' else path.name
    if not re.fullmatch('[a-z0-9._-]{1,23}',name) or name in names: raise ValueError(name)
    names.add(name)
    data=verified if library else path.read_bytes()
    if not data or (kind in ('SOURCE','LIBRARY') and len(data)>8192): raise ValueError(f)
    if kind=='LIBRARY' and len(name)>22: raise ValueError(f)
    lba=START+len(buf)//512
    # An NXV1 file already ends with its own little-endian CRC32. Index
    # the payload, as every valid file has the same whole-file residue.
    checksum=zlib.crc32(data[:-4] if kind=='CARD' else data)
    if kind=='CARD' and data[-4:]!=checksum.to_bytes(4,'little'): raise ValueError(f)
    files.append(f'    {{"{name}",ROM_{kind},{lba},{len(data)},0x{checksum:08x}u}},')
    buf.extend(data)
    buf.extend(bytes(-len(data)%512))
if len(buf)>(LIMIT-START)*512: raise ValueError('resource area full')
Path('build/os/rom.bin').write_bytes(buf)
Path('build/os/rom.inc').write_text('\n'.join(files)+'\n')
