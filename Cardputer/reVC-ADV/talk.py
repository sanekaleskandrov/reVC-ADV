"""Extract timed mission briefings from the user's cutscene tracks and Russian GXT."""
from pcmodels import *
import subprocess,shutil
from story import lookup,page,b
tmp=Path(os.environ['TEMP'])/'opencode'
u=lambda i:st.unpack_from('<I',b,i)[0]
t=u(u(3)+3);m=[u(t+20+4*j) for j in range(97)]
sections='GENERA4 GENERA5 BARON1 BARON2 BARON3 BARON4 BARON5 KENT1 SERG1 SERG3 SERG2 BANKJ1 BANKJ2 BANKJ3 BANKJ4 PHIL1 PHIL2 PORN1 PORN2 PORN3 PORN4 PROT1 PROT2 PROT3 COUNT1 COUNT2 CAP_1 FINALE BIKE1 BIKE2 BIKE3 CUBAN1 CUBAN2 CUBAN3 CUBAN4 HAIT1 HAIT2 HAIT3 ROCK1 ROCK2 ROCK3'.split()
groups={}
for i,section in zip([*range(10,36),*range(51,66)],sections):
    a,z=m[i:i+2]
    track=re.search(rb'\xe4\x02([A-Z_0-9]+)',b[a:z])
    name=track[1].decode().lower()
    start=b.index(b'\xe7\x02',a+track.start(),z)
    end=b.index(b'\xea\x02',start,z)
    groups[i]=name,section,start,end
def audio(file='talk.bin',lines=None):
    exe=shutil.which('ffmpeg') or next((tmp/'elkino-review/ffmpeg/imageio_ffmpeg/binaries').glob('ffmpeg*.exe'))
    pcm=bytearray();rows=[];toc={}
    for i,(name,section,start,end) in groups.items():
        labels=dict(lookup(section.encode()))
        if name=='ice_1':labels[b'ICC1_O']=dict(lookup(b'MAIN'))[b'ICC1_O']
        samples=subprocess.check_output([exe,'-loglevel','error','-i',root/'Audio'/(('fin2' if name=='fin_2' else name)+'.mp3'),'-vn','-ac','1','-ar','16000','-f','mulaw','-'])
        if name=='finale':samples=samples[:round(88.56*16000)] # End of the camera path, before credits.
        cues=[]
        for hit in re.finditer(rb'\xbc\x00([0-9A-Z_]{2,8})',b[start:end]):
            key=hit[1];pc=hit.start()+start
            checks=list(re.finditer(rb'(?:\x1a\x00|\x04\x00\x02\x74\x2b)(?:\x05(..)|\x01(....)|\x04(.))',b[max(start,pc-100):pc],re.S))
            if not checks or key not in labels:continue
            at=int.from_bytes(b''.join(checks[-1].groups(b'')),'little')*16
            if at>=len(samples) or (cues and at<=cues[-1][0]):continue
            cues.append((at,list(page(labels[key]))))
        assert cues,(i,name)
        first=len(rows)
        for k,(at,pics) in enumerate(cues):
            stop=cues[k+1][0] if k+1<len(cues) else len(samples)
            for j,pic in enumerate(pics):
                cue=at+(stop-at)*j//len(pics)
                finish=at+(stop-at)*(j+1)//len(pics)
                rows.append((len(pcm)+(cue if k or j else 0),len(pcm)+cue,len(pcm)+finish,pic))
        toc[i]=(first,len(rows),len(pcm))
        pcm+=samples
        print(i,name,len(cues),round(len(samples)/16000,1),flush=True)
    if lines:
        for i,pairs in lines.items():
            first=len(rows);origin=len(pcm)
            for name,text in pairs:
                samples=subprocess.check_output([exe,'-loglevel','error','-i',root/'Audio'/(name+'.wav'),'-vn','-ac','1','-ar','16000','-f','mulaw','-'])
                pics=list(page(text))
                for j,pic in enumerate(pics):
                    cue=len(pcm)+len(samples)*j//len(pics)
                    rows.append((cue,cue,len(pcm)+len(samples)*(j+1)//len(pics),pic))
                pcm+=samples
            toc[i]=(first,len(rows),origin)
    off=1536+len(rows)*1692
    with (sd/file).open('wb') as f:
        f.write(st.pack('<4sI',b'VCT1',len(rows)))
        for i in range(97):
            a,z,x=toc.get(i,(0,0,0));f.write(st.pack('<3I',a,z,off+x))
        f.write(bytes(1536-f.tell()))
        for x,y,z,pic in rows:f.write(st.pack('<3I',off+x,off+y,off+z)+pic)
        f.write(pcm)
    print(len(toc),len(rows),'pages',round(len(pcm)/16000,2),'seconds',off+len(pcm),'bytes')
def movie(i,full,file='talk.bin'):
    import cine
    n=groups[i][0]
    frame=cine.scene(n)
    with (sd/file).open('rb') as f:
        f.seek(8+12*i);a,z,first=st.unpack('<3I',f.read(12))
        f.seek(1536+(z-1)*1692+8);end=st.unpack('<I',f.read(4))[0]
    seconds=(end-first)/16000
    sheet=Image.new('RGB',(512,128))
    for j in range(8):sheet.paste(frame((j+.5)*seconds/8),(j%4*128,j//4*64))
    sheet.save(tmp/('preview-'+n+'.png'))
    if not full:return
    palette=sheet.quantize(256,method=Image.Quantize.MEDIANCUT)
    path=tmp/(n+'.vc2')
    with path.open('wb') as f:
        p=palette.getpalette()+[0]*768
        for j in range(256):
            r,g,b=p[3*j:3*j+3];f.write(st.pack('>H',(r>>3)<<11|(g>>2)<<5|(b>>3)))
        for j in range(math.ceil(seconds/.2)):
            im=frame(.04+j*.2).resize((96,48),Image.Resampling.BOX)
            f.write(im.quantize(palette=palette,dither=Image.Dither.NONE).tobytes())
    print(i,n,path.stat().st_size,flush=True)
def pack():
    with (sd/'movies.bin').open('wb') as f:
        f.write(b'VCM1'+bytes(508));table=[0]*97
        for i,(name,*_) in groups.items():
            frag=tmp/(name+'.vc2')
            if not frag.exists():continue
            table[i]=f.tell();f.write(frag.read_bytes())
        print(sum(bool(x) for x in table),f.tell(),'bytes')
        f.seek(4);f.write(st.pack('<97I',*table))
if __name__=='__main__':
    if '--audio' in sys.argv:audio()
    if '--pack' in sys.argv:pack()
    for arg in sys.argv[1:]:
        if arg.isdigit():movie(int(arg),'--full' in sys.argv)
