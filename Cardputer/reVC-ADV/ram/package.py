"""Build a self-contained, private SD bundle and a save-safe update."""
from pathlib import Path
import hashlib,struct,zipfile
project=Path(__file__).resolve().parents[1]
src=project/'BinDeck'
dest=project.parent
image=src/'Firmware/VC-RAM.bin'
raw=image.read_bytes()
assert raw[0:2]==b'\xe9\x02' and raw[12:14]==b'\x09\0' and raw[23]==1
assert hashlib.sha256(raw[:-32]).digest()==raw[-32:]
assert len(raw)<=0x5c000 and len(raw)%16==0
assert b'VC RGB565' in raw and b'sectors\0' not in raw
body=src/'Games/VC/body.bin'
data=body.read_bytes()
assert data[:4]==b'VCP1'
offsets=struct.unpack_from('<4889I',data,4)
assert offsets[0]==39*512 and offsets[-1]==len(data)
for a,b in zip(offsets,offsets[1:]):
    assert 0<b-a<=1294*6 and b%512==0
    j=0
    while True:
        start,n=struct.unpack_from('<HH',data,a)
        a+=4
        if not n:
            assert start==0 and j and a<=b and not any(data[a:b])
            break
        assert j<=start<start+n<=4032
        j=start+n
        a+=4*n
        assert a+4<=b
print('PASS 4888 depth/colour frames')
blank=b''.join(bytes(496)+b'REVC-ADV-RAM-V1'+bytes([i]) for i in range(2))
assert len(blank)==1024
def digest(b):return hashlib.sha256(b).hexdigest()
with zipfile.ZipFile(dest/'reVC-ADV-Display.zip') as original:
    resources={}
    for line in original.read('SHA256SUMS.txt').decode().splitlines():
        sha,name=line.split('  ')
        if name.startswith('games/VC/'):
            local=project/'SD/VC'/Path(name).name
            assert digest(local.read_bytes())==sha
            resources['Games/VC/'+local.name]=local
assert len(resources)==37
for fresh in (False,True):
    p=dest/('reVC-ADV-BinDeck.zip' if fresh else 'reVC-ADV-BinDeck-Update.zip')
    files={'Firmware/VC-RAM.bin':image,'Games/VC/body.bin':body,
           'README.md':project/'ram/README.md','CODES.md':project/'CODES.md',
           'CAMPAIGN.md':project/'CAMPAIGN.md'}
    if fresh:
        files.update(resources)
        files['Games/VC/ramvc.sav']=blank
    manifest=[]
    with zipfile.ZipFile(p,'w',zipfile.ZIP_DEFLATED,compresslevel=5) as z:
        for name,path in files.items():
            buf=path if isinstance(path,bytes) else path.read_bytes()
            manifest.append(digest(buf)+'  '+name)
            z.writestr(name,buf)
        z.writestr('SHA256SUMS.txt','\n'.join(manifest)+'\n')
    with zipfile.ZipFile(p) as z:
        for line in z.read('SHA256SUMS.txt').decode().splitlines():
            sha,name=line.split('  ')
            assert digest(z.read(name))==sha,name
    sha=digest(p.read_bytes())
    p.with_suffix('.zip.sha256').write_text(sha+'  '+p.name+'\n')
    print('PASS',p.name,len(manifest),p.stat().st_size,sha)
