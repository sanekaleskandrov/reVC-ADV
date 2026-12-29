"""Capture cutscene + measured 360 degree turn on a Cardputer running reVC."""
from pathlib import Path
import time,struct,serial
from serial.tools.list_ports import comports
from PIL import Image
if not any(p.device=='COM7' and p.vid==0x303a and p.pid==0x1001 for p in comports()):
    raise SystemExit('Cardputer not connected')
port=serial.Serial(port=None,baudrate=115200,timeout=10,write_timeout=2)
port.dtr=port.rts=False
port.port='COM7'
def grab(name):
    port.write(b'V')
    assert port.read_until(b'VC FRAME\n',768).endswith(b'VC FRAME\n')
    raw=port.read(64800)
    assert len(raw)==64800
    im=Image.new('RGB',(240,135))
    im.putdata([((x>>11)*255//31,((x>>5)&63)*255//63,(x&31)*255//31) for x, in struct.iter_unpack('>H',raw)])
    im.resize((720,405),0).save(Path(__file__).with_name(name+'.png'))
with port:
    port.reset_input_buffer();port.write(b'?')
    started=time.monotonic();state=0;turn=None
    while time.monotonic()-started<62:
        line=port.read_until(b'\n',128)
        if not line.startswith(b'VC '):continue
        print(round(time.monotonic()-started,2),line.decode(errors='replace').strip(),flush=True)
        if state==0 and (line.startswith(b'VC PLAY ') or line.startswith(b'VC VOICE ') and int(line.split()[2])>45):
            if line.startswith(b'VC VOICE '):grab('cardputer-intro')
            port.write(b'B');state=1
        elif b'TURN64 MS' in line:
            turn=64000/int(line.split()[3])
            print('Turn FPS:',turn);state=2
        elif state>=2 and line.startswith(b'VC PLAY '):
            if state==2:t=time.monotonic();frame=int(line.split()[2]);state=3
            else:
                idle=(int(line.split()[2])-frame)/(time.monotonic()-t)
                print('Stationary FPS:',idle)
                assert turn and idle>0
                grab('cardputer-hud');break
        elif b'PAUSE' in line or b'CANCEL' in line:raise SystemExit('Benchmark interrupted by keyboard')
    else:raise SystemExit('No completed benchmark')
