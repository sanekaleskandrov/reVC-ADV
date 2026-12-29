from pathlib import Path
import re,zipfile,struct,shutil
here=Path(__file__).parent
driver=here.parent/'VCmini'
main=here/'main'
main.mkdir(exist_ok=True)
for f in ('CMakeLists.txt','main/CMakeLists.txt','main/game.h','main/board.cpp'):
    if not (here/f).exists():shutil.copy(driver/f,here/f)
(here/'build.ps1').write_text((driver/'build.ps1').read_text().replace('cobalt-bay-adv','revc-adv-scm').replace('cobalt-build','revc-adv-build').replace('VCmini.bin','reVC-test.bin'))
archive=zipfile.ZipFile(here.parent/'PotatoLite-src.zip')
def get(f):return archive.read('src/control/'+f).decode('latin1').replace('\r','')
(main/'ScriptCommands.h').write_text(get('ScriptCommands.h'),encoding='utf8')
src=get('Script.cpp')
code=src[src.index('CRunningScript::CollectParameters('):src.index('int32 CRunningScript::CollectNextParameterWithoutIncreasingPC')].strip()
code=code.replace('*((int32*)&CTheScripts::ScriptSpace[varIndex])','readVar(varIndex)')
code=code.replace('varIndex >= 0 && ','')
hdr=get('Script.h')
args=hdr[hdr.index('ARGUMENT_END = 0'):hdr.index('};',hdr.index('ARGUMENT_END = 0'))]
(main/'args.inc').write_text('enum {\n'+args+'};\nvoid\n'+code+'\n')
print('Extracted CRunningScript::CollectParameters and opcode enum')
from PIL import Image
game=Path('G:/GTA - Vice City')
sd=here/'SD'/'VC'
sd.mkdir(parents=True,exist_ok=True)
shutil.copy(game/'data/main.scm',sd/'main.scm')
with open(game/'models/gta3.img','rb') as img:
    for offset,n,name in struct.iter_unpack('<II24s',(game/'models/gta3.dir').read_bytes()):
        if name.partition(b'\0')[0].lower()==b'player.dff':
            img.seek(offset*2048)
            data=img.read(n*2048)
            assert struct.unpack_from('<I',data)[0]==16
            (sd/'player.dff').write_bytes(data[:12+struct.unpack_from('<I',data,4)[0]])
        if name.partition(b'\0')[0].lower()==b'player.txd':
            img.seek(offset*2048)
            tx=img.read(n*2048)
            assert tx[139]==1 and struct.unpack_from('<HH',tx,132)==(256,256)
            im=Image.frombytes('RGBA',(256,256),tx[144:144+32768],'bcn',1).resize((128,128))
            (sd/'player.raw').write_bytes(b''.join(struct.pack('>H',(r>>3)<<11|(g>>2)<<5|(b>>3)) for r,g,b,a in im.getdata()))
assert all((sd/n).exists() for n in ('player.dff','player.raw'))
