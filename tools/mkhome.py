"""Create a new 1 MiB NEXUS Home volume, never overwrite a user disk."""
from pathlib import Path
import re
import struct
import sys
import zlib

def valid_name(raw):
    return re.fullmatch(rb'[A-Za-z0-9_-][A-Za-z0-9_.-]{0,22}',raw) is not None

def volume(files):
    disk=bytearray(1024*1024)
    header=bytearray(2048)
    struct.pack_into("<8sII",header,0,b'NXHOME01',1,32)
    for i,(name,content) in enumerate(files.items()):
        data=content.encode() if isinstance(content,str) else content
        if len(data)>8192 or not valid_name(name.encode()) or i>=32:
            raise ValueError(name)
        struct.pack_into("<24sIIII",header,16+i*40,name.encode(),len(data),zlib.crc32(data),1,0)
        base=4096+i*16384
        disk[base:base+len(data)]=data
    struct.pack_into("<I",header,2044,zlib.crc32(header[:2044]))
    disk[:2048]=header
    disk[2048:4096]=header
    return disk

if __name__=="__main__":
    # A portable kit keeps the two source examples alongside the launcher.
    examples = Path('build/sdk/examples') if Path('build/sdk/sdk.json').is_file() else Path('examples')
    data=volume({
        "welcome.txt":"Welcome to NEXUS.\n\nThis volume is separate from the boot image.\nType help in the terminal to explore.\n",
        "fib.nex":(examples/'fib.nex').read_text(),
        "lens.nex":(examples/'lens.nex').read_text(),
        "notes.txt":"My first day in NEXUS\n",
    })
    with open(sys.argv[1],"xb") as f:
        f.write(data)
