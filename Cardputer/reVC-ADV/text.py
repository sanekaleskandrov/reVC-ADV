from pathlib import Path
import struct
gxt=Path('G:/GTA - Vice City/text/american.gxt').read_bytes()
assert gxt[:4]==b'TABL'
def size(p):return struct.unpack_from('<I',gxt,p)[0]
for p in range(8,8+size(4),12):
    if gxt[p:p+8].rstrip(b'\0')==b'INTRO':
        start=size(p+8)
        q=start+16+size(start+12)
        assert gxt[start+8:start+12]==b'TKEY' and gxt[q:q+4]==b'TDAT'
        (Path(__file__).parent/'SD/VC/intro.gxt').write_bytes(gxt[start:q+8+size(q+4)])
        break
else:raise ValueError('Missing INTRO text')
