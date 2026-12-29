"""Short non-musical effects from the supplied Vice City SFX bank."""
from pcmodels import *
sys.path.append(str(Path(os.environ['TEMP'])/'opencode/vc-tools'))
import numpy as np
# eSfxSample in the supplied Potato AudioSamples.h; SDT positions are byte offsets.
ids=[1,8,17,18,23,25,27,42,43,47,50,54,57,59,62,66,68,74,77,82,85,88,90,
     136,137,147,165,167,168,173,174,268,284,288]
table=(root/'Audio/sfx.SDT').read_bytes()
with (root/'Audio/sfx.RAW').open('rb') as raw,(sd/'effects.bin').open('wb') as f:
    f.write(b'VFX1'+bytes(508))
    for k,i in enumerate(ids):
        offset,length,rate,start,end=st.unpack_from('<5I',table,20*i)
        assert length%2==0 and 6000<=rate<=50000
        raw.seek(offset)
        pcm=np.frombuffer(raw.read(length),'<i2').astype(float)
        signal=np.interp(np.arange(0,len(pcm),rate/16000),np.arange(len(pcm)),pcm)
        if i in (1,8,25,27,82,268,284,288):
            loop=signal[int(start*8000/rate):int((end+2)*8000/rate)]
            signal=np.concatenate([signal,np.tile(loop,1+16384//len(loop))])
        signal=signal[:16384].copy()
        if i not in (8,268,284,288):
            signal[-320:]*=np.linspace(1,0,320)
        signal*=min(4,(36 if i in (8,268,284,288) else 95)/max(1,abs(signal).max()))
        samples=signal.round().clip(-127,127).astype('i1').tobytes()
        f.seek(4+4*k);f.write(st.pack('<2H',i,len(samples)))
        f.seek(512+k*16384);f.write(samples.ljust(16384,b'\0'))
    print(len(ids),'effects;',f.tell(),'bytes')
