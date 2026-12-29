"""Read a reVC framebuffer from the Cardputer, without changing boot mode."""
from pathlib import Path
import time, struct
import serial
from serial.tools.list_ports import comports
from PIL import Image

if not any(p.device=='COM7' and p.vid==0x303a and p.pid==0x1001 for p in comports()):
    raise SystemExit('Cardputer not connected')
port=serial.Serial(port=None,baudrate=115200,timeout=4,write_timeout=2)
port.dtr=port.rts=False
port.port='COM7'
with port:
    start=time.monotonic()
    while time.monotonic()-start<45:
        line=port.read_until(b'\n',128)
        if not line.startswith(b'VC '):continue
        print(round(time.monotonic()-start,2),line.decode(errors='replace').strip(),flush=True)
        if line.startswith((b'VC LOAD ',b'VC SCM ',b'VC BOOT ')):continue
        port.write(b'V')
        if not port.read_until(b'VC FRAME\n',512).endswith(b'VC FRAME\n'):continue
        raw=port.read(64800)
        if len(raw)!=64800:raise IOError(f'Frame truncated: {len(raw)} bytes')
        im=Image.new('RGB',(240,135))
        im.putdata([((x>>11)*255//31,((x>>5)&63)*255//63,(x&31)*255//31) for x, in struct.iter_unpack('>H',raw)])
        im.resize((720,405),0).save(Path(__file__).with_name('cardputer-hud.png'))
        print('Cardputer frame received')
        for i in range(2):
            print(round(time.monotonic()-start,2),port.readline()[:65])
        break
    else:raise SystemExit('No reVC frame received')
