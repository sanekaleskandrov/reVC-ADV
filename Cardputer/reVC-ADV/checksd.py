"""Check the packed SD directory and Lua example on a disposable card image."""
from pathlib import Path
import os,subprocess,struct,tempfile,zipfile,shutil,hashlib

root=Path(__file__).parent
tmp=Path(os.environ['TEMP'])/'opencode'
with tempfile.TemporaryDirectory(dir=tmp) as d,zipfile.ZipFile(root.parent/'reVC-ADV-Display.zip') as archive:
    sd=Path(d)/'SD'
    for path in archive.namelist():
        if path.startswith('games/VC/'):archive.extract(path,sd)
    p=sd/'games/VC'
    manifest=archive.read('SHA256SUMS.txt').decode().splitlines()
    assert len(manifest)==38
    for line in manifest:
        digest,path=line.split('  ')
        raw=archive.read(path) if path=='Firmware/reVC.bin' else (sd/path).read_bytes()
        assert hashlib.sha256(raw).hexdigest()==digest,path
    print('PASS 38 firmware and game hashes')
    shutil.copy(root/'routes.test',d)
    shutil.copy(root/'chapters.test',d)
    def run(*args,code=0):
        test=subprocess.run([tmp/'revc-save.exe',*args],cwd=d,capture_output=True,timeout=60)
        assert test.returncode==code,(args,test.returncode,test.stdout[-200:])
        return test.stdout.decode()
    print(run('core').strip().splitlines()[-1])
    core=p/'core.bin'
    clean=core.read_bytes()
    # One single-bit fault per record, including pages first accessed in gameplay.
    for sector in [0,1,15,28,32,34,*range(43,97)]:
        damaged=bytearray(clean)
        damaged[sector*512]^=1
        core.write_bytes(damaged)
        run('core',code=240)
    core.write_bytes(clean)
    print('PASS damaged VCR1 header and 59 individual CRC failures')
    life=p/'life.bin'
    for pos in (0,512,1567):
        with life.open('r+b') as out:
            out.seek(pos);orig=out.read(1);out.seek(pos);out.write(bytes([orig[0]^1]))
        run('fallback')
        with life.open('r+b') as out:
            out.seek(pos);out.write(orig)
    life.rename(p/'missing')
    run('fallback')
    life.write_bytes(b'VCL1')
    run('fallback')
    life.unlink()
    (p/'missing').rename(life)
    print('PASS life.bin missing, truncated, header or traits damaged: legacy walk cycle')
    print(run('roadtest').strip().splitlines()[-1])
    print('\n'.join(run('physics').splitlines()[-3:]))
    for f in p.glob('*.sav'):f.unlink()
    print('\n'.join(run('language').splitlines()[-2:]))
    assert (p/'advlng.cfg').read_bytes()==b'VCEN'
    (p/'advlng.cfg').unlink()
    for code,arg in [(archive.read('example.lua'),'lua'),(b'while true do end','invalid'),
                     (b'''function main()
                          setCharHealth(PLAYER_PED,64)
                          setCharArmour(PLAYER_PED,51)
                          forceWeatherNow(2)
                          if not applyCheat("YOUWONTTAKEMEALIVE") or storeWantedLevel(0)~=2 then return end
                          clearWantedLevel(0)
                          while true do
                            if isKeyDown(9) and getCharHealth(1)==64 and getCharArmour(1)==51
                             and getCurrentWeather()==2 and storeWantedLevel(0)==0 and getMissionsPassed()==0 then
                              printStringNow("MISSION MONEY 0 USD",1000)
                            end
                            wait(0)
                          end
                        end''','lua'),
                     (b'bad<','invalid'),(b'x={};for i=1,3000 do x[i]=i end','invalid'),
                     (b'os.execute()','invalid'),(b'-'*4097,'invalid')]:
        (p/'mod.lua').write_bytes(code)
        run(arg)
    (p/'mod.lua').unlink()
    print('PASS Lua example and invalid scripts')
    print(run().splitlines()[-1])
    saves=sorted((struct.unpack_from('<4I',f.read_bytes()),f) for f in p.glob('*.sav'))
    run('37')
    saves[1][1].write_bytes(b'bad')
    run('1')
    saves[0][1].write_bytes(b'bad')
    run('0')
    for i in range(244):
        magic=0x31564352 if i<=37 else 0x33564352
        (p/'adv1.sav').write_bytes(struct.pack('<4I',magic,1,i,magic^1^(i*0x85ebca6b&0xffffffff)))
        run(str(i))
    print('PASS 244 checkpoints and corrupt save fallback')
    val=37+(1234<<8)
    (p/'adv1.sav').write_bytes(struct.pack('<4I',0x32564352,1,val,0x32564352^1^(val*0x85ebca6b&0xffffffff)))
    assert 'score 4684' in run('37')
    inv=bytes(100)
    crc=0x34564352^1^(val*0x85ebca6b&0xffffffff)
    for v in inv:crc=(crc^v)*16777619&0xffffffff
    (p/'adv1.sav').write_bytes(struct.pack('<4I',0x34564352,1,val,crc)+inv)
    assert 'score 4684' in run('37')
    inv=bytes(132)
    crc=0x35564352^1^(val*0x85ebca6b&0xffffffff)
    for v in inv:crc=(crc^v)*16777619&0xffffffff
    (p/'adv1.sav').write_bytes(struct.pack('<4I',0x35564352,1,val,crc)+inv)
    assert 'score 4684' in run('37')
    inv=bytes(144)
    crc=0x36564352^1^(val*0x85ebca6b&0xffffffff)
    for v in inv:crc=(crc^v)*16777619&0xffffffff
    (p/'adv1.sav').write_bytes(struct.pack('<4I',0x36564352,1,val,crc)+inv)
    assert 'score 4684' in run('37')
    print('PASS all six older save formats')
    (p/'adv1.sav').unlink()
    print('\n'.join(run('inventory').splitlines()[-3:]))
    saves=sorted(p.glob('*.sav'),key=lambda f:struct.unpack_from('<I',f.read_bytes(),4)[0])
    saves[-1].write_bytes(saves[-1].read_bytes()[:-2])
    assert 'stage 243' in run('243')
    for f in saves:f.unlink()
    print('\n'.join(run('campaign').splitlines()[-5:]))
    for f in p.glob('*.sav'):f.unlink()
    (p/'adv1.sav').write_bytes(struct.pack('<4I',0x31564352,1,37,0x31564352^1^(37*0x85ebca6b&0xffffffff)))
    optional={'voice.bin','cuts.bin','garage.bin','skins.bin','chapters.bin','talk.bin','movies.bin','extra.bin','front.bin','effects.bin','special.bin','bonus.bin','detail.bin','events.bin','action.bin','rooms.bin','blocks.bin','crowd.bin','english.bin'}
    optional.update(('motion.bin','drive.bin','life.bin'))
    for f in list(p.glob('*')):
        if f.suffix=='.sav':continue
        f.rename(p/'missing')
        run('37',code=0 if f.name in optional else 30)
        (p/'missing').rename(f)
    for name in ['graph.bin','people.bin','city.bin','main.scm','story.bin','horizon.bin','core.bin']:
        f=p/name
        f.rename(p/'full')
        f.write_bytes(b'bad')
        run('37',code=30)
        f.unlink()
        (p/'full').rename(f)
    print('PASS missing and truncated files')
    for f in list(p.glob('*')):f.rename(p.parent/f.name)
    p.rmdir()
    print(run('37').splitlines()[-1])
    (sd/'games').rename(sd/'VC')
    print(run('37').splitlines()[-1])
