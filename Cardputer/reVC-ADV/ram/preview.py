"""Export original RGB565 captures, keeping device and PC output separate."""
from pathlib import Path
import struct,sys,wave
from PIL import Image

root=Path(__file__).resolve().parents[1]/'BinDeck'
if '--device' in sys.argv:
    root=root/'device'
    names=sorted(f.stem for f in root.glob('*.rgb'))
else:
    names=['walk','crowd','side','front','traffic','flow','drive','car-side','pcj600','code']
    raw=(root/'mix.pcm').read_bytes()
    assert len(raw)==102400*4
    with wave.open(str(root/'sfx-test.wav'),'wb') as out:
        out.setparams((1,2,16000,0,'NONE',''))
        out.writeframes(b''.join(struct.pack('<h',a) for a,b in struct.iter_unpack('<hh',raw) if a==b))
assert names
sheet=Image.new('RGB',(960,270*((len(names)+1)//2)))
for i,name in enumerate(names):
    p=root/(name+'.rgb')
    raw=p.read_bytes()
    assert len(raw)==64800
    im=Image.new('RGB',(240,135))
    im.putdata([((x>>11)*255//31,((x>>5)&63)*255//63,(x&31)*255//31)
                for x, in struct.iter_unpack('>H',raw)])
    im.resize((720,405),Image.Resampling.NEAREST).save(p.with_suffix('.png'))
    sheet.paste(im.resize((480,270),Image.Resampling.NEAREST),(i%2*480,i//2*270))
sheet.save(root/'preview.png')
