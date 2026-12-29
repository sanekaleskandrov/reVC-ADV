"""Use the S3 ROM loader; never issue a flash write or select an OTA partition."""
from pathlib import Path
import os,sys,hashlib,struct,subprocess,serial,io,zipfile,time
from serial.tools.list_ports import comports
project=Path(__file__).resolve().parents[1]
temp=Path(os.environ['TEMP'])/'opencode'
work=temp/'vc-deck'
esp=temp/'cardputer-esptool-570/esptool-windows-amd64/esptool.exe'
serial_port=os.environ.get('VC_PORT','COM7')
def board():
    if not any(d.device==serial_port and d.vid==0x303a and d.pid==0x1001 and
               (d.serial_number or '').replace(':','').upper()==os.environ['VC_BOARD_ID'].replace(':','').upper() for d in comports()):
        raise RuntimeError('Expected Cardputer ADV on '+serial_port)
def check(path):
    b=path.read_bytes()
    assert __debug__ and b[0]==233 and b[12:14]==b'\t\0' and b[23]==1 and hashlib.sha256(b[:-32]).digest()==b[-32:]
    n=24;xor=239;segments=[];start=struct.unpack_from('<I',b,4)[0]
    if path.name=='VC-RAM.bin':
        assert len(b)<=0x5c000 and len(b)%16==0 and b[1]==2 and start%4==0
        assert 0x40374000<=start<0x403cb700
    for _ in range(b[1]):
        a,size=struct.unpack_from('<II',b,n);n+=8
        assert not (a|size)&3 and size and any(lo<=a<a+size<=hi for lo,hi in
             [(0x40374000,0x403cb700),(0x3fc88000,0x3fcdb700),(0x50000000,0x50002000),(0x600fe000,0x600fffe8)])
        segments.append((a,a+size))
        for v in b[n:n+size]:xor^=v
        n+=size
    assert 33<=len(b)-n<=48 and b[-33]==xor and any(lo<=start<hi for lo,hi in segments)
    if path.name=='VC-RAM.bin':
        physical=sorted((lo-0x6f0000,hi-0x6f0000) if 0x40374000<=lo<0x403cb700 else (lo,hi) for lo,hi in segments)
        assert physical[0][1]<=physical[1][0]
    print(path.name,len(b),hex(start),hashlib.sha256(b).hexdigest(),flush=True)
    return b
def load(path):
    check(path);board()
    exe=[esp] if esp.exists() else [sys.executable,'-m','esptool']
    r=subprocess.run(exe+['--chip','esp32s3','--port',serial_port,'--no-stub','--after','no-reset','load-ram',path],capture_output=True,timeout=55)
    if r.returncode or os.environ['VC_BOARD_ID'].replace(':','').lower().encode('ascii') not in r.stdout.lower().replace(b':',b''):raise RuntimeError((r.stdout[-700:],r.stderr[-500:]))
    print('RAM loaded',flush=True)
def port():
    board();p=serial.Serial(None,115200,write_timeout=4,timeout=1)
    p.dtr=p.rts=False;p.port=serial_port;return p
def launch(p):
    def wait(prefix,seconds=12):
        finish=time.monotonic()+seconds
        while time.monotonic()<finish:
            line=p.readline()
            if line:print(line,flush=True)
            if line.startswith(prefix):return line.strip()
        raise RuntimeError('No '+repr(prefix))
    try:line=wait(b'BD LIST ',5)
    except RuntimeError:
        p.write(b'?')
        line=wait(b'BD LIST ')
    for i in range(100):
        if line.upper().endswith(b' RAM VC3D.BIN'):break
        p.write(b'S');line=wait(b'BD LIST ')
    else:raise ValueError('Too many entries')
    p.write(b'E')
    if not wait(b'BD INFO ').upper().endswith(b' RAM VC3D.BIN'):raise ValueError('Selection changed')
    p.write(b'E')
    wait(b'BD VERIFIED SHA256 / RUN',30)
    wait(b'VC LOAD 95',35)
def upload(init=False,poses=False):
    sys.path.insert(0,str(project/'sd-transfer'))
    from send import send, request
    path=project/'BinDeck/Firmware/VC-RAM.bin'
    if init:
        b=b''.join(bytes(496)+b'REVC-ADV-RAM-V1'+bytes([i]) for i in range(2))
        assert len(b)==1024
        path=Path('ramvc.sav')
    elif poses:
        path=project/'BinDeck/Games/VC/body.bin'
        b=path.read_bytes()
        assert b[:4]==b'VCP1' and struct.unpack_from('<I',b,4+4*4888)[0]==len(b)
    else:b=check(path)
    index=39 if init else 40 if poses else 38
    helper=temp/'vc-copy-ram/build/vc_copy.bin'
    assert b'/sd/Firmware/VC-RAM.bin' in helper.read_bytes()
    load(helper)
    with port() as p,zipfile.ZipFile(io.BytesIO(),'w') as archive:
        assert request(p,b'?',12)=='HELLO 16384'
        try:
            archive.writestr(path.name,b)
            send(p,archive,index,path.name)
            assert request(p,b'B'+struct.pack('<III',index,len(b),archive.getinfo(path.name).CRC),180)==f'EXISTS {index}'
            print('SD readback OK')
        finally:
            assert request(p,b'Q',12)=='BYE 0'
if __name__=='__main__':
    action=sys.argv[1]
    if action in ('upload','init','poses'):upload(action=='init',action=='poses');sys.exit()
    if action=='load':load(temp/'vc-deck-test/VC-RAM.bin')
    elif action=='release':load(project/'BinDeck/Firmware/VC-RAM.bin')
    elif action in ('deck','run'):load(temp/'vc-launch/BinDeck.bin')
    elif action!='session':raise ValueError(action)
    with port() as p:
        if action=='run':launch(p)
        for item in sys.argv[2:]:
            cmd,seconds,*dest=item.split(':');p.timeout=float(seconds)
            if cmd!='-':p.write(cmd.encode())
            if cmd=='!':
                line=p.readline();print(line,flush=True)
                while line and b'RGB565' not in line:
                    line=p.readline();print(line,flush=True)
                if b'RGB565' in line:
                    rgb=p.read(64800);assert len(rgb)==64800
                    shots=project/'BinDeck'/'device'
                    shots.mkdir(parents=True,exist_ok=True)
                    (shots/(dest[0]+'.rgb')).write_bytes(rgb)
                else:raise RuntimeError('No framebuffer header')
            else:print(repr(p.read(1800)[:1200]),flush=True)
