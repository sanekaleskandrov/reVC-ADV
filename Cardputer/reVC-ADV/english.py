"""Pair original English GXT cues with the installed Russian page timings."""
import struct as st
from PIL import Image,ImageFont,ImageDraw
import story
from pcmodels import root,sd

def cues():
    for section,_ in st.iter_unpack('<8sI',story.g[8:8+st.unpack_from('<I',story.g,4)[0]]):
        section=section.rstrip(b'\0')
        for key,text in story.lookup(section):
            yield (section,key),text

def existing():
    data=(sd/'story.bin').read_bytes()[32:]
    for pos in range(0,len(data),1680):
        yield data[pos:pos+1680]
    for name in ('talk.bin','bonus.bin'):
        with (sd/name).open('rb') as f:
            count=st.unpack('<4sI',f.read(8))[1]
            f.seek(1536)
            for _ in range(count):
                yield f.read(1692)[12:]

def wrap(words,n):
    for size in range(12,7,-1):
        font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',size)
        lines=[]
        for word in words.split():
            if lines and font.getlength(lines[-1]+' '+word)<=223:lines[-1]+=' '+word
            else:lines.append(word)
        if len(lines)<=4*n and all(font.getlength(l)<=224 for l in lines):break
    else:raise ValueError(words)
    for i in range(n):
        part=lines[i*len(lines)//n:(i+1)*len(lines)//n] or lines
        image=Image.new('1',(224,60));pen=ImageDraw.Draw(image)
        for j,line in enumerate(part):pen.text((0,15*j+1),line,font=font,fill=1)
        yield image.tobytes()

def build():
    old=list(existing());assert len(old)==1080
    # Identical Russian phrases can have different English lines. Use
    # the exact SCM key for story.bin and the scene's GXT table elsewhere.
    early={i:key.encode() for _,key,i in story.cues}
    import talk
    scenes=dict(talk.groups)
    import bonus
    tables={}
    for filename,base,groups in [('talk.bin',257,scenes),('bonus.bin',861,bonus.groups)]:
        with (sd/filename).open('rb') as f:
            for idx,(_,section,*_) in groups.items():
                f.seek(8+12*idx)
                a,z=st.unpack('<II',f.read(8))
                for j in range(a,z):tables[base+j]=section.encode()
    wanted=set(old)
    matches={}
    for key,text in cues():
        if not text.strip():continue
        pics=tuple(story.page(text))
        if pics[0] in wanted:matches.setdefault(pics[0],[]).append((pics,key))
    story.g=(root/'bonus/Localizations/Original 1.0 [Eng]/TEXT/american.gxt').read_bytes()
    story.table={}
    en=dict(cues())
    result=[];missing=[];duplicates=0
    while len(result)<len(old):
        i=len(result)
        choices=[(p,k) for p,k in matches.get(old[i],[]) if list(p)==old[i:i+len(p)] and k in en]
        if len(choices)>1:
            choices=[(p,k) for p,k in choices if k[1]==early.get(i) or k[0]==tables.get(i)] or choices
        if not choices:
            missing.append(i);result.append(bytes(1680));continue
        duplicates+=len(set(en[k] for _,k in choices))>1
        pics,key=max(choices,key=lambda p:len(p[0]))
        result.extend(wrap(en[key],len(pics)))
    print('Pages',len(result),'missing',missing[:30],'ambiguous',duplicates)
    assert not missing and not duplicates and len(result)==1080 and all(any(p) for p in result)
    with (sd/'english.bin').open('wb') as f:
        f.write(b'VEN1'+bytes(508))
        for i,name in enumerate(['Resume','Map','Statistics','Controls','Settings','Retry stage','Pause','Loading']):
            image=Image.new('1',(112,18))
            font=ImageFont.truetype('C:/Windows/Fonts/arialbi.ttf',13 if i<6 else 18)
            ImageDraw.Draw(image).text((0,-2),name,font=font,fill=1)
            f.write(image.tobytes())
        f.write(bytes(2560-f.tell()))
        f.writelines(result)

if __name__=='__main__':build()
