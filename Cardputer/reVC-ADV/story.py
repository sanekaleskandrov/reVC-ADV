"""Prepare text pages from the installed Russian GXT, ordered by SCM print commands."""
from pcmodels import *
from PIL import ImageFont,ImageDraw
g=(root/'text/american.gxt').read_bytes()
b=(sd/'main.scm').read_bytes()
font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',12)
table={128+i:x for i,x in enumerate('БВГДЖЗИЙЛМНПУФЦЧШЩЫЬЭЮЯбвгджзийлмнпуфцчшщыьэюяъ')}
table[173]='Я';table[174]='я';table[175]='ъ'
table.update(str.maketrans('acekoptxACEKOPTX','асекортхАСЕКОРТХ'))
def lookup(section):
    p=next(off for name,off in st.iter_unpack('<8sI',g[8:8+st.unpack_from('<I',g,4)[0]]) if name.rstrip(b'\0')==section)
    if section!=b'MAIN':p+=8
    assert g[p:p+4]==b'TKEY'
    size=st.unpack_from('<I',g,p+4)[0]
    for pos,key in st.iter_unpack('<I8s',g[p+8:p+8+size]):
        start=p+16+size+pos;end=start
        while g[end:end+2]!=b'\0\0':end+=2
        data=g[start:end].decode('utf-16le')
        yield key.rstrip(b'\0'),re.sub('~.~','',data).translate(table)
def page(text):
    lines=['']
    for word in text.split(' '):
        test=(lines[-1]+' '+word).strip()
        if font.getlength(test)>224:lines.append(word)
        else:lines[-1]=test
    for i in range(0,len(lines),4):
        pic=Image.new('1',(224,60));pen=ImageDraw.Draw(pic)
        for j,line in enumerate(lines[i:i+4]):pen.text((0,j*15),line,fill=1,font=font)
        yield pic.tobytes()
if __name__!='__main__' and __name__!='story':
    raise RuntimeError('Unexpected import')
data=[];starts=[0];cues=[]
for section,pattern,start,stop in [(b'INTRO',b'INT[123]_.*',235182,246600),(b'HOTEL',b'INTB_.*',249713,251589),
                                  (b'LAWYER1',b'LAW1_[A-Z]',251589,253600),(b'LAWYER1',b'LAWP_.*',257700,260500),
                                  (b'LAWYER2',b'LAW2_[A-Z]',264557,266000),(b'LAWYER2',b'LAW2B_[A-Z]',266600,268200),
                                  (b'LAWYER2',b'LAW2C_[A-Z]',270200,271200),(b'LAWYER3',b'LAW3_[A-Z]',278114,279500),
                                  (b'LAWYER4',b'LAW4_[A-Z]',287341,289500),
                                  (b'GENERA1',b'GEN1_[A-Z]',299107,301531),
                                  (b'GENERA2',b'COL2_[A-Z]',308675,310154),
                                  (b'GENERA2',b'COL2_([1-5]|6A)',310154,318830),
                                  (b'GENERA3',b'GEN3_[A-Z]',318830,321655)]:
    lines=[]
    for key,text in lookup(section):
        if not re.fullmatch(pattern,key):continue
        pc=b.find(key+b'\0',start,stop)
        if pc>=0:lines.append((pc,key,text))
    assert lines
    for pc,key,text in sorted(lines):
        cues.append((pc,key.decode(),len(data)))
        data.extend(page(text))
    starts.append(len(data))
if __name__=='story':
    # Keep importing lookup() and page() read-only for the extended campaign.
    pass
elif '--voice' in sys.argv:
    from voice import convert
    convert(b,cues,data,starts)
    sys.exit(0)
else:
    with (sd/'story.bin').open('wb') as f:
        f.write(st.pack('<4s14H',b'GXT3',*starts))
        f.writelines(data)
    print('GXT pages',starts)
    radar=Image.new('RGB',(1024,1024))
    for i in range(64):
        b=asset('radar%02d.txd'%i)
        radar.paste(Image.frombytes('RGBA',(128,128),b[144:8336],'bcn',1),((i%8)*128,(i//8)*128))
    with (sd/'map.bin').open('wb') as f:
        for r,g,b in radar.resize((135,135),Image.Resampling.LANCZOS).get_flattened_data():
            f.write(st.pack('>H',(r>>3)<<11|(g>>2)<<5|(b>>3)))
