"""Rasterize the local DejaVu fonts into 4-bit NEXUS glyph coverage tables."""
import struct
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw

chars=''.join(chr(i) for i in range(32,127))+''.join(chr(i) for i in range(0x410,0x450))+'Ёё·«»—–…№°→←↑↓×÷✓'
def face(name,size,height,baseline):
    font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/'+name+'.ttf',size)
    glyphs=bytearray()
    index=bytearray()
    for c in (chars[:27] if size>30 else chars):
        advance=round(font.getlength(c))
        w=max(advance,font.getbbox(c)[2])+1
        im=Image.new("L",(w,height))
        ImageDraw.Draw(im).text((0,baseline),c,255,font=font,anchor='ls')
        index.extend(struct.pack('<IBB',len(glyphs),advance,w))
        data=list(im.getdata())
        for i in range(0,len(data),2):
            glyphs.append((data[i]//17)|((data[i+1]//17)<<4))
    index.extend(bytes(6*len(chars)-len(index)))
    return bytes([height])+index+glyphs

table=[face('DejaVuSans',14,20,15),face('DejaVuSans-Bold',17,24,18),
       face('DejaVuSansMono',15,20,15),face('DejaVuSans',12,16,12),
       face('DejaVuSans-Bold',26,34,26),face('DejaVuSans',68,82,66)]
data=bytearray(len(table)*4)
for i,f in enumerate(table):
    struct.pack_into('<I',data,i*4,len(data))
    data+=f
Path('os/assets/atlas.bin').write_bytes(data)
