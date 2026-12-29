"""Package only the three files for updating an existing BinDeck installation."""
from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile, ZIP_DEFLATED

root=Path(__file__).resolve().parents[1]
files={'Firmware/VC3D.bin':root/'BinDeck/Firmware/VC-RAM.bin',
       'Games/VC/ped3d.bin':root/'SD/VC/ped3d.bin',
       'Games/VC/fx3d.bin':root/'SD/VC/fx3d.bin',
       'VC3D.md':root/'ram/VC3D.md','CODES.md':root/'CODES.md'}
image=files['Firmware/VC3D.bin'].read_bytes()
assert image[:2]==b'\xe9\x02' and image[23]==1 and sha256(image[:-32]).digest()==image[-32:]
assert files['Games/VC/ped3d.bin'].stat().st_size==512+132*72*2048
assert files['Games/VC/fx3d.bin'].stat().st_size==512+48*65536
out=root.parent/'VC3D-BinDeck-Update.zip'
manifest=[]
with ZipFile(out,'w',ZIP_DEFLATED,compresslevel=5) as z:
    for name,p in files.items():
        b=p.read_bytes()
        z.writestr(name,b)
        manifest.append(sha256(b).hexdigest()+'  '+name)
    z.writestr('SHA256SUMS.txt','\n'.join(manifest)+'\n')
with ZipFile(out) as z:
    for line in z.read('SHA256SUMS.txt').decode().splitlines():
        digest,name=line.split('  ')
        assert sha256(z.read(name)).hexdigest()==digest
print(out.name,out.stat().st_size,sha256(out.read_bytes()).hexdigest())
