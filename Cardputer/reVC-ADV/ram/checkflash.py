import os
"""Compare a read-only ROM dump with the baseline. Do not print private data."""
from device import board,esp,temp
import hashlib,subprocess,time
board()
before=(temp/'adv-vc-deck-before.bin').read_bytes()
assert len(before)==8388608 and hashlib.sha256(before).hexdigest()=='bbb340ea28c36269c0fd11488352e52dabd9c139c88c14d8a167eb5709bba851'
dest=temp/('adv-vc-deck-after-'+time.strftime('%Y%m%d-%H%M%S')+'.bin')
assert not dest.exists()
out=subprocess.run([esp,'--chip','esp32s3','--port','COM7','--baud','921600',
                    '--after','hard-reset','read-flash','0','0x800000',dest],
                   capture_output=True,timeout=240)
if out.returncode or os.environ['VC_BOARD_ID'].lower().encode('ascii') not in out.stdout:
    raise RuntimeError((out.stdout[-400:],out.stderr[-400:]))
now=dest.read_bytes()
assert len(now)==len(before)
print('Full flash',hashlib.sha256(now).hexdigest())
print('OTA sequence numbers',*[int.from_bytes(now[p:p+4],'little') for p in (0xe000,0xf000)])
print('0x630000 app descriptor', 'DeckDuo' if now[0x630050:0x630059]==b'deck_duo\0' else 'other')
for p in (temp/'gd-card-copy/approved-630000.bin',temp/'gd-card-copy/board-630000.bin'):
    if p.is_file() and now[0x630000:0x790000]==p.read_bytes():
        print('0x630000 identical to',p.name)
for name,a,b in [('Boot',0,0x8000),('Partitions',0x8000,0x9000),('NVS',0x9000,0xe000),
                 ('OTA',0xe000,0x10000),('Launcher',0x10000,0x160000),('Core dump',0x160000,0x170000),
                 ('Bruce',0x170000,0x5c0000),('SPIFFS',0x5c0000,0x630000),
                 ('PocketDuo',0x630000,0x790000),('Remaining',0x790000,len(before))]:
    diff=[hex(i) for i in range(a,b,4096) if before[i:i+4096]!=now[i:i+4096]]
    print(name,'unchanged' if not diff else f'{len(diff)} different sectors, first {diff[0]}')
