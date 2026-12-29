"""Build a separate effects-only bank; keep the original VFX1 install usable."""
from pcmodels import root, sd, st
import numpy as np

# PC SDT numbering (the extra police dispatch lines shift the engine banks).
ids = [1,8,17,18,23,25,27,42,43,47,50,54,57,59,62,66,68,74,77,82,85,88,90,
       136,137,147,165,167,168,173,174,268,284,288,44,45,46,269,271,272,274,
       289,291,292,294,304,315,28]
assert len(ids)==48
table=(root/'audio/sfx.SDT').read_bytes()
with (root/'audio/sfx.RAW').open('rb') as raw, (sd/'fx3d.bin').open('wb') as out:
    out.write(b'VFX2'+bytes(508))
    for i, sample in enumerate(ids):
        offset,length,rate,start,end=st.unpack_from('<5I',table,sample*20)
        raw.seek(offset)
        pcm=np.frombuffer(raw.read(length),'<i2').astype(float)
        loop=sample in (1,8,25,27,28) or sample>=268
        if loop:
            assert 0<=start<end<length
            pcm=pcm[start//2:end//2+1]
        pcm-=pcm.mean()
        sound=np.interp(np.arange(0,len(pcm),rate/16000),np.arange(len(pcm)),pcm)
        if loop:
            # Cross the seam once, not once per 1-second slice.
            n=min(128,len(sound)//8)
            sound[-n:]+=np.linspace(0,1,n)*(sound[:n]-sound[-n:])
            sound=sound[n:]
            if len(sound)<2600:sound=np.tile(sound,1+2600//len(sound))
        else:
            sound[-100:]*=np.linspace(1,0,100)
        assert 128<len(sound)<65536
        peak=93 if loop else 110
        data=np.rint(sound*peak/max(1,np.abs(sound).max())).astype('i1').tobytes()
        out.seek(4+4*i);out.write(st.pack('<HH',sample,len(data)))
        out.seek(512+65536*i);out.write(data.ljust(65536,b'\0'))
        if sample==27:print('Police siren:',len(data)/16000,'s')
