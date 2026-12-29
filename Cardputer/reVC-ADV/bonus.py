"""Second scenes, property purchases, telephone and taxi dialogue in the provided SCM."""
from talk import *
groups.clear()
cuts=['col_5b','cok_2b','cok_4a2','ass_2','bank_2b','bank_3b','cnt_1b','fin_2','finale',
      'car_1','ice_1','tax_1','drug_1']
for i,n in enumerate(cuts,1):
    a=b.index(b'\xe4\x02'+n.upper().encode()+b'\0',235182)
    start=b.index(b'\xe7\x02',a)
    end=b.index(b'\xea\x02',start)
    section='GENERA5 BARON2 BARON4 BARON5 BANKJ2 BANKJ3 COUNT1 FINALE FINALE CARBUY ICECUT TAXICUT BOATBUY'.split()[i-1]
    groups[i]=n,section,start,end
def voices():
    lines={}
    main=dict(lookup(b'MAIN'))
    for i in range(67,75):
        body=b[m[i]:m[i+1]]
        section=('ASSIN'+str(i-66) if i<72 else 'TAXIWA'+str(i-71)).encode()
        labels=main|dict(lookup(section))
        names=re.findall(rb'\xcf\x03\x04[\x01\x02]((?:JOB|TAX)[0-9]_[0-9A-Z]+)',body)
        keys=re.findall(rb'\xbc\x00((?:ASM|TAX)[0-9]_[0-9A-Z]+)',body)
        count=2 if i in (72,74) else 3
        lines[i]=[(n.decode(),labels[k]) for n,k in zip(names[:count],keys[:count])]
        assert len(lines[i])==count
        if i in (72,74):
            assert names[count:]==keys[count:]
            lines[i+3]=[(n.decode(),labels[n]) for n in names[count:]]
    audio('bonus.bin',lines)
def assemble():
    with (sd/'bonus.bin').open('r+b') as out:
        out.seek(4);count=st.unpack('<I',out.read(4))[0]
        out.seek(1536+1692*(count-1)+8);end=st.unpack('<I',out.read(4))[0]
        out.seek(end);out.truncate()
        table=[0]*14
        for i,n in enumerate(cuts,1):
            table[i]=out.tell()
            out.write((tmp/(n+'.vc2')).read_bytes())
        print('Bonus',count,'pages,',out.tell(),'bytes')
        out.seek(1200);out.write(st.pack('<14I',*table))
if __name__=='__main__':
    if '--audio' in sys.argv:voices()
    if '--pack' in sys.argv:assemble()
    for arg in sys.argv[1:]:
        if arg.isdigit():movie(int(arg),'--full' in sys.argv,'bonus.bin')
