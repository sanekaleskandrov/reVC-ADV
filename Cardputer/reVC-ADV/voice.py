"""Use the local cutscene tracks and the cutscene timer checks preceding GXT commands."""
from pathlib import Path
import os, re, struct, subprocess, shutil
from pcmodels import sd, root

def convert(script,cues,data,starts):
    assert (sd/'story.bin').read_bytes()==struct.pack('<4s14H',b'GXT3',*starts)+b''.join(data)
    ffmpeg=shutil.which('ffmpeg') or next((Path(os.environ['TEMP'])/'opencode/elkino-review/ffmpeg/imageio_ffmpeg/binaries').glob('ffmpeg*.exe'))
    tracks=dict(zip(['INT1','INT2','INT3','INTB','LAW1','LAWP','LAW2','LAW2B','LAW2C','LAW3','LAW4','GEN1','COL2','GEN3'],
                    ['int_a','int_m','int_d','int_b','law_1a','law_1b','law_2a','law_2b','law_2c','law_3','law_4','col_1','col_2','col_3a']))
    grouped={}
    for pc,key,index in cues:
        if 243<=index<249:
            track=key.lower()+'.wav'
            ms=0
        else:
            track=tracks[key.split('_')[0]]+'.mp3'
            assert track[:-4].upper().encode()+b'\0' in script[pc-12000:pc]
            checks=list(re.finditer(rb'\x1a\x00(?:\x05(..)|\x01(....)|\x04(.))\x02\xf0\x01',script[pc-180:pc],re.S))
            ms=int.from_bytes(next(x for x in checks[-1].groups() if x),'little')
        grouped.setdefault(track,[]).append((index,ms*16))
    assert len(grouped)==20
    header=8+len(data)*12
    pcm=bytearray()
    markers=[]
    sources=list(grouped)
    for i,track in enumerate(sources):
        samples=subprocess.check_output([ffmpeg,'-loglevel','error','-i',str(root/'Audio'/track),'-vn','-ac','1','-ar','16000','-f','mulaw','-'])
        base=header+len(pcm)
        lines=grouped[track]
        for j,(index,at) in enumerate(lines):
            assert index==len(markers)
            nxt,end=lines[j+1] if j+1<len(lines) else (grouped[sources[i+1]][0][0] if i+1<len(sources) else len(data),len(samples))
            assert 0<=at<end<=len(samples),(track,index,at,end,len(samples))
            for k in range(index,nxt):
                begin=at+(end-at)*(k-index)//(nxt-index)
                finish=at+(end-at)*(k+1-index)//(nxt-index)
                markers.append((base+(begin if j or k!=index else 0),base+begin,base+finish))
        pcm+=samples
    assert all(x[2]==y[0] for x,y in zip(markers,markers[1:]))
    with (sd/'voice.bin').open('wb') as f:
        f.write(struct.pack('<4sI',b'VCA1',len(markers)))
        for marker in markers:f.write(struct.pack('<III',*marker))
        f.write(pcm)
    print(len(sources),'tracks',len(markers),'pages',round(len(pcm)/16000,1),'seconds',header+len(pcm),'bytes')
