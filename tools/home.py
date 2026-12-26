"""Read a powered-off NEXUS Home volume or pack a new, separate image."""
import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import struct
import zlib
from mkhome import valid_name, volume
from sources import project_bytes, read_project, read_regular

DISK_SIZE=1<<20
HEADER=2048
EXTENT=254*512
START=1032*512
ENTRY=struct.Struct('<24sIIII')

@dataclass
class Version:
    revision: int
    name: str
    files: dict


def filename(raw):
    name,sep,_=raw.partition(b'\0')
    if not sep or not valid_name(name):
        raise ValueError('invalid name')
    return name.decode('ascii')


def decode(disk,offset,snapshot):
    head=disk[offset:offset+HEADER]
    magic,revision,count=struct.unpack_from('<8sII',head)
    if not any(head):
        return None
    if magic!=(b'NXSAVE01' if snapshot else b'NXHOME01') or count!=32:
        raise ValueError('invalid header')
    if zlib.crc32(head[:-4])!=struct.unpack_from('<I',head,HEADER-4)[0]:
        raise ValueError('metadata CRC mismatch')
    name=filename(head[1296:1320]) if snapshot else 'Home'
    files={}
    cursor=offset+HEADER
    for i in range(count):
        raw,size,checksum,_,bank=ENTRY.unpack_from(head,16+i*ENTRY.size)
        if bank>1:
            raise ValueError('invalid bank')
        if not raw[0]:
            continue
        key=filename(raw)
        if size>8192 or key in files:
            raise ValueError(f'invalid entry {i+1}')
        pos=4096+i*16384+bank*8192
        if snapshot:
            pos=cursor
            cursor+=size
            if cursor>offset+EXTENT:
                raise ValueError('snapshot exceeds capacity')
        data=disk[pos:pos+size]
        if len(data)!=size or zlib.crc32(data)!=checksum:
            raise ValueError(f'file CRC mismatch for {key}')
        files[key]=data
    return Version(revision,name,files)


def versions(path):
    disk=read_regular(path,DISK_SIZE)
    if len(disk)!=DISK_SIZE:
        raise ValueError('expected a 1 MiB Home image')
    result={}
    locations=[('A',0),('B',HEADER)]+[(str(i+1),START+i*EXTENT) for i in range(4)]
    for key,offset in locations:
        try:
            result[key]=decode(disk,offset,key.isdecimal())
        except ValueError as error:
            result[key]=str(error)
    result['live']=max((result[k] for k in ('A','B') if isinstance(result[k],Version)),
                       key=lambda v:v.revision, default=None)
    return result


def write_new(dest,data):
    with dest.open('xb') as f:
        f.write(data)


def pack(folder,dest):
    files={}
    for path in sorted(folder.iterdir()):
        if len(files)>=32 or not valid_name(os.fsencode(path.name)):
            raise ValueError(f'invalid name or more than 32 files at {path}')
        files[path.name]=read_regular(path,8192)
    write_new(dest,volume(files))
    print(f'{len(files)} files packed into {dest}')


def unpack(version,dest):
    dest.mkdir(mode=0o700)
    for name,data in version.files.items():
        with (dest/name).open('xb') as f:
            f.write(data)
    print(f'{len(version.files)} files from {version.name} r{version.revision} in {dest}')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest='operation',required=True)
    commands={
        'list':'inspect the available versions and list files',
        'unpack':'copy the selected version to a new directory',
        'pack':'create a new Home image from a directory',
        'from-project':'create a new Home image from a .nex.zip archive',
        'to-project':'export the named Home sources to a new .nex.zip archive',
    }
    for action,help_text in commands.items():
        p=sub.add_parser(action,help=help_text)
        p.add_argument('source',type=Path)
        if action!='list':
            p.add_argument('destination',type=Path)
        if action=='to-project':
            p.add_argument('names',nargs='+',metavar='NAME',
                           help='entry file first, then its local imports')
        if action in ('list','unpack','to-project'):
            p.add_argument('--slot',default='live',choices=['live','A','B','1','2','3','4'])
    args=parser.parse_args()
    try:
        if args.operation=='pack':
            pack(args.source,args.destination)
            return
        if args.operation=='from-project':
            if not args.source.name.endswith('.nex.zip') or args.destination.suffix!='.img':
                raise ValueError('expected PROJECT.nex.zip NEW.img')
            sources=read_project(args.source)
            write_new(args.destination,volume(sources))
            print(f'{len(sources)} sources in {args.destination}')
            return
        all_versions=versions(args.source)
        chosen=all_versions[args.slot]
        if args.operation=='list':
            for key,ver in all_versions.items():
                status=(f'{ver.name}  r{ver.revision}  {len(ver.files)} files'
                        if isinstance(ver,Version) else ver or 'empty')
                print(f'{key:>4}   {status}')
        if not isinstance(chosen,Version):
            raise ValueError(f'{args.slot} unavailable ({chosen or "empty"}). Try --slot 1..4, A or B.')
        if args.operation=='list':
            for name,data in chosen.files.items():
                print(f'{len(data):>7} B   {name}')
        elif args.operation=='to-project':
            if not args.destination.name.endswith('.nex.zip'):
                raise ValueError('expected a new .nex.zip file')
            write_new(args.destination,project_bytes(chosen.files,args.names))
            print(f'{len(args.names)} sources from {chosen.name} r{chosen.revision} in {args.destination}')
        else:
            unpack(chosen,args.destination)
    except (OSError,ValueError) as error:
        parser.error(str(error))

if __name__=='__main__':
    main()
