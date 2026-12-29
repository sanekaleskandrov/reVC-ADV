"""Extract shop displays, price tags, ammo quantities and Chopper Checkpoints from main.scm."""
from pathlib import Path
exec(Path(__file__).with_name('chapters.py').read_text(encoding='utf8').split('# Each tuple:')[0])

sales=[]
stores=[]
for name in 'AMMU1 AMMU2 AMMU3 HARD1 HARD2 HARD3'.split():
    a=b.index(b'\xa4\x03'+name.encode())
    code=b[a:b.index(b'\xa4\x03',a+10)]
    display=list(re.finditer(rb'\x07\x01\x05(..)\x06(....)\x06(....)\x06(....)',code,re.S))
    models=list(dict.fromkeys(int.from_bytes(j[1],'little') for j in display))
    if name.startswith('AMMU'):models.append(0)
    tags=list(re.finditer(rb'\xe5\x01G_COST..(?:\x04(.)|\x05(..))',code,re.S))
    assert len(models)==len(tags)
    x,y=[round(st.unpack('<f',display[1][k])[0]) for k in (2,3)]
    x,y=xy(grid.snap(pos(x,y)))
    stores.append((x,y,len(sales),len(tags)))
    for model,tag in zip(models,tags):
        price=int.from_bytes(tag[1] or tag[2],'little')
        give=re.search(rb'\xb1\x01\x02\x08\x00\x04.(?:\x04(.)|\x05(..))',code[tag.start():tag.start()+350],re.S)
        amount=max(1,int.from_bytes(give[1] or give[2],'little')) if give else 0
        assert bool(model)==bool(amount) and price>0
        sales.append((price,model-258 if model else 0,amount))
    print(name,stores[-1],sales[-len(tags):])

routes=[];start=[0]
for j in range(84,88):
    code=b[table[j]:table[j+1]]
    coords=[round(st.unpack('<f',p[1])[0]) for p in re.finditer(rb'\x05\x00\x02..\x06(....)',code,re.S)]
    assert len(coords)==3*[29,17,17,22][j-84]
    routes+=list(zip(*[iter(coords)]*3))
    start.append(len(routes))
with (base/'main/shops.inc').open('w') as f:
    print('constexpr struct Store{int16 x,y;uint8_t first,n;} stores[]={',file=f)
    for row in stores:print('{%d,%d,%d,%d},'%row,file=f)
    print('};\nconstexpr struct Sale{uint16 cost;uint8_t id,amount;} goods[]={',file=f)
    for row in sales:print('{%d,%d,%d},'%row,file=f)
    print('};\nconstexpr int heliStart[]={'+','.join(map(str,start))+'};',file=f)
    print('constexpr int16 heliRoute[][3]={',file=f)
    for row in routes:print('{%d,%d,%d},'%row,file=f)
    print('};',file=f)
