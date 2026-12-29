"""Convert raw 240x135 wire captures from device.py, without a renderer."""
from pathlib import Path
import os,struct,sys
from PIL import Image
work=Path(os.environ['TEMP'])/'opencode/vc-deck'
for name in sys.argv[1:]:
    raw=(work/(name+'.rgb')).read_bytes()
    assert len(raw)==64800
    rgb=Image.new('RGB',(240,135))
    rgb.putdata([((x>>11)*255//31,((x>>5)&63)*255//63,(x&31)*255//31)
                 for x, in struct.iter_unpack('>H',raw)])
    rgb.resize((480,270),Image.Resampling.NEAREST).save(work/(name+'.png'))
