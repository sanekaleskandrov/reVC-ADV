"""Use only with build.ps1 -Probe. Hardware gameplay checks with writes disabled."""
from pathlib import Path
import time,struct,serial,sys
from PIL import Image
from serial.tools.list_ports import comports
assert any(p.device=='COM7' and p.vid==0x303a and p.pid==0x1001 for p in comports())
port=serial.Serial(port=None,baudrate=115200,timeout=10,write_timeout=2)
port.dtr=port.rts=False
port.port='COM7'
def until(prefix):
    start=time.monotonic()
    while time.monotonic()-start<65:
        line=port.read_until(b'\n',150)
        if line.startswith(b'VC '):print(line.decode(errors='replace').strip(),flush=True)
        if line.startswith(prefix):return int(line.split(b' heap ')[0].split()[-1])
    raise TimeoutError(prefix)
def grab(name):
    port.write(b'V')
    assert port.read_until(b'VC FRAME\n',2048).endswith(b'VC FRAME\n')
    raw=port.read(64800)
    assert len(raw)==64800
    im=Image.new('RGB',(240,135))
    im.putdata([((x>>11)*255//31,((x>>5)&63)*255//63,(x&31)*255//31) for x, in struct.iter_unpack('>H',raw)])
    im.resize((720,405),0).save(Path(__file__).with_name('cardputer-'+name+'.png'))
def driving_stats(op):
    count={b'D':64,b'U':192,b'K':512}[op]
    print(count,'frames, total FPS:',count*1000/until(b'VC DRIVE MS'))
    until(b'VC METRES')
    seated=until(b'VC SEATED')
    ms=until(b'VC CAR MS')
    metres=until(b'VC CAR M')
    assert 0<seated<=count and ms>0 and metres>1
    print(seated,'frames in car,',metres,'metres, FPS:',seated*1000/ms)
    for i in range(10):until(b'VC DRIVE US')
with port:
    port.reset_input_buffer()
    port.write(b'?')
    if '--life' in sys.argv:
        until((b'VC VOICE ',b'VC PLAY '))
        for op,name in [(b'4','conversation'),(b'5','cower'),(b'6','counter'),(b'7','crowd')]:
            port.write(op)
            assert until(b'VC PROBE')==op[0],name
            if op==b'7':
                print('Crowd FPS:',96000/until(b'VC CROWD MS'))
            else:
                port.write(b'?')
                until(b'VC PLAY ')
            grab(name)
        if '--physics' not in sys.argv:sys.exit(0)
        port.write(b'?')
    if '--physics' in sys.argv:
        until((b'VC VOICE ',b'VC PLAY '))
        checks=[(b'1','gpsdrive',1),(b'2','fallen',14),(b'3','wasted',1),(b'D','drive',0)]
        if '--runs' in sys.argv:checks.extend([(b'U','road',0),(b'K','long',0)])
        for op,name,frames in checks:
            port.write(op)
            assert until(b'VC PROBE')==op[0],name
            if frames:
                for _ in range(frames):
                    port.write(b'?')
                    until(b'VC PLAY ')
            else:driving_stats(op)
            grab(name)
        sys.exit(0)
    if '--language' in sys.argv:
        until((b'VC VOICE ',b'VC PLAY '))
        port.write(b'-')
        assert until(b'VC PROBE')==ord('-')
        port.write(b'?')
        until(b'VC PLAY')
        grab('hesoyam')
        port.write(b'+')
        assert until(b'VC PROBE')==ord('+')
        for i in range(3):
            assert until(b'VC AUDIO')==i
            until(b'VC VOICE')
            grab('english%d'%i)
        sys.exit(0)
    if '--shore' in sys.argv:
        until((b'VC VOICE ',b'VC PLAY '))
        port.write(b'Y')
        assert until(b'VC PROBE')==ord('Y')
        port.write(b'?')
        first=until(b'VC PLAY')
        grab('sprint')
        while until(b'VC PLAY')<first+80:pass
        grab('shore')
        port.write(b'J')
        assert until(b'VC PROBE')==ord('J')
        port.write(b'?')
        until(b'VC PLAY')
        grab('boat')
        sys.exit(0)
    until(b'VC VOICE')
    if '--long' in sys.argv:
        port.write(b'K')
        assert until(b'VC PROBE')==ord('K')
        driving_stats(b'K')
        grab('long')
        for mode,task in [(b'E','The Shootist'),(b'Q','Marthas Mug Shot')]:
            port.write(mode)
            assert until(b'VC PROBE')==mode[0],task
            print('PASS',task)
            port.write(b'?')
            until(b'VC PLAY')
        sys.exit(0)
    for mode,name in [(b'D','drive'),(b'U','road'),(b'H','night'),(b'J','boat'),(b'A','flight'),(b'C','rc'),(b'T','taxi'),(b'G','race'),(b'R','rampage'),(b'W','rifle'),(b'S','stunt'),(b'I','hotel'),(b'O','range'),(b'P','police'),(b'Z','scope'),(b'F','flames'),(b'X','codes'),(b'N','finale'),(b'L','ending')]:
        port.write(mode)
        assert until(b'VC PROBE')==mode[0],name
        if mode in (b'D',b'U'):
            driving_stats(mode)
        elif mode in (b'N',b'L'):
            assert until(b'VC AUDIO')>=1024
            assert until(b'VC AUDIO')>=1024
        else:
            port.write(b'?')
            until(b'VC PLAY')
        grab(name)
