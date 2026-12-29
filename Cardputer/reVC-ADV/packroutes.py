"""Use one byte per radar step. Each sample covers at most ten grid moves."""
from pathlib import Path
import re
main=Path(__file__).parent/'main'
source=(main/'routes.inc').read_text()
points=[tuple(map(int,p)) for p in re.findall(r'\{(-?\d+),(-?\d+)\}',source)]
off=list(map(int,source.split('routeStart[]={')[1].split('}')[0].split(',')))
deltas={};indices=[]
for start,end in zip(off,off[1:]):
    x,y=points[start]
    for u,v in points[start:end]:
        indices.append(deltas.setdefault((u-x,v-y),len(deltas)))
        x,y=u,v
assert len(deltas)<256 and len(indices)==len(points)
with (main/'directions.inc').open('w') as f:
    for kind,name,values in [('int16','originPoints',[points[k] for k in off[:-1]]),('int8_t','directions',deltas)]:
        print('constexpr '+kind+' '+name+'[][2]={',file=f)
        for p in values:print('{%d,%d},'%p,file=f)
        print('};',file=f)
    print('constexpr uint16 routeStart[]={'+','.join(map(str,off))+'};',file=f)
    print('constexpr uint8_t steps[]={'+','.join(map(str,indices))+'};',file=f)
print(len(deltas),'directions;',len(indices),'steps')
