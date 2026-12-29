// VCA1: sample offsets to the beginning, subtitle cue and end of each GXT page.
// Audio and subtitles share a clock, including pauses and manual page jumps.
namespace Voice {
static FILE* file;
static FILE* video;
static uint32 clipStart,clipEnd,clipOffset,lastFrame;
static bool muted;
static int follow;
static bool bonus;
static int current=-1;
static bool background,sound=true;
static uint32 first,cue,end,cursor;
static float silentTime;
static void stop(){
    if(file)fclose(file);
    if(video)fclose(video);
    video=nullptr;clipOffset=lastFrame=0;
    follow=0;bonus=false;
    file=nullptr;current=-1;background=false;
}
static bool extendedPage(){
    int i=pageIndex-1024;
    return englishPage(257+(bonus?604:0)+i)||bulkRead(file,caption,sizeof caption,1536+i*1692+12);
}
static void begin(){
    current=pageIndex;silentTime=0;
    if(current>=1024){
        uint32 pos[3];
        uint32 row=1536+(current-1024)*1692;
        if(!bulkRead(file,pos,12,row)||pos[0]<clipStart||pos[0]>pos[1]||pos[1]>=pos[2]||pos[2]>64000000||
           !extendedPage()){
            stop();pageIndex=-1;return;
        }
        first=cursor=pos[0];cue=pos[1];end=pos[2];return;
    }
    if(!file){
        file=openData("voice.bin");
        uint32 h[2];
        if(!bulkRead(file,h,8,0)||memcmp(h,"VCA1",4)||h[1]!=pages[13]){
            if(file)fclose(file);
            file=nullptr;return;
        }
        video=openData("cuts.bin");
        uint32 magic;
        if(video&&(!bulkRead(video,&magic,4,0)||memcmp(&magic,"VCC1",4))){
            fclose(video);video=nullptr;
        }
    }
    uint32 pos[3];
    if(!bulkRead(file,pos,12,8+current*12)||pos[0]<8+12*pages[13]||
       pos[0]>pos[1]||pos[1]>=pos[2]||pos[2]>64000000||pos[2]-pos[0]>16000*60){
        stop();current=pageIndex;return;
    }
    first=cursor=pos[0];cue=pos[1];end=pos[2];
    if(video&&(!clipOffset||cursor<clipStart||cursor>=clipEnd)){
        uint32 table[14][3];
        clipOffset=0;background=false;
        if(bulkRead(video,table,sizeof table,4))for(auto& r:table){
            if(r[0]<=cursor&&cursor<r[1]&&r[1]<=64000000&&r[2]>=512&&r[2]<64000000){
                clipStart=r[0];clipEnd=r[1];clipOffset=r[2];break;
            }
        }
    }
}
static bool picture(){
    if(!video||!clipOffset)return false;
    auto palette=zBuffer+7000;
    bool small=current>=1024;
    int size=small?4608:8192;
    uint32 pos=clipOffset+512+((cursor-first>=640?cursor-640:first)-clipStart)/(small?3200:1920)*size;
    if(background&&lastFrame==pos)return true;
    if((!background&&!bulkRead(video,palette,512,clipOffset))||
        !bulkRead(video,scratch.tiles,size,pos)){
        fclose(video);video=nullptr;clipOffset=0;background=false;return false;
    }
    if(!background)memset(screen,0,sizeof screen);
    for(int y=0;y<120;y++){
        auto row=scratch.tiles+(small?(y*2/5)*96:(y*8/15)*128);
        for(int x=0;x<240;x++)screen[3+y][x]=palette[row[small?x*2/5:x*8/15]];
    }
    lastFrame=pos;
    return true;
}
static void frame(float dt){
    if(current!=pageIndex)begin();
    if(pageIndex<0)return;
    bool done=false;
    if(file&&sound&&!muted){
        auto raw=scratch.tiles;
        auto stereo=reinterpret_cast<int16*>(raw+640);
        int n=min(uint32(640),end-cursor);
        bool ok=bulkRead(file,raw,n,cursor);
        for(int i=0;ok&&i<n;i++){
            int a=raw[i]^255,v=(((a&15)*8+132)<<((a>>4)&7))-132;
            stereo[2*i]=stereo[2*i+1]=a&128?-v:v;
        }
        if(!ok||!playSamples(stereo,n)){
            muted=true;voiceEvent(-1);
        }else{
            if(cursor==first)voiceEvent(current);
            cursor+=n;done=cursor==end;
        }
    }else if(file){cursor+=min(end-cursor,uint32(clamp(dt,0.f,.2f)*16000));done=cursor==end;}
    if(!file){silentTime+=clamp(dt,0.f,.2f);done=silentTime>=4.5f;}
    // The movie only repaints rows 3..122. Remove the entire old caption
    // before taking another background snapshot, including the bottom bar.
    if(background)memcpy(screen[107],zBuffer,28*sizeof screen[0]);
    uint32 old=lastFrame;
    if(!picture()&&!background){
        render();
        if(!ready){stop();return;}
    }
    if(!background||old!=lastFrame){
        memcpy(zBuffer,screen[107],28*sizeof screen[0]);
        background=true;
    }
    if(!file||cursor>=cue){
        int rows=4;
        while(rows>1){
            bool ink=false;
            for(int j=15*(rows-1);j<15*rows;j++)for(auto b:caption[j])if(b)ink=true;
            if(ink)break;
            rows--;
        }
        int part=0;
        if(rows>2){
            float fraction=file?float(cursor-cue)/(end-cue):silentTime/4.5f;
            if(fraction>=2.f/rows)part=2;
        }
        int count=min(2,rows-part);
        for(int line=0;line<count;line++){
            int lo=224,hi=-1;
            auto pixel=[&](int x,int y){return caption[(part+line)*15+y][x>>3]&(128>>(x&7));};
            for(int y=0;y<15;y++)for(int x=0;x<224;x++)if(pixel(x,y)){lo=min(lo,x);hi=max(hi,x);}
            int dx=(239-lo-hi)/2,dy=132-12*(count-line);
            for(int pass=0;pass<2;pass++)for(int y=0;y<15;y++)for(int x=lo;x<=hi;x++)if(pixel(x,y)){
                int yy=dy+min(11,max(0,y-2)),xx=x+dx;
                if(!pass)dot(xx,yy,1,0);else screen[yy][xx]=0xffff;
            }
        }
    }
    if(done){
        if(++pageIndex>=pageEnd)endDialogue();
        else showPage();
    }
}
}
static void startScene(int id,bool bonus){
    Voice::stop();
    auto fp=openData(bonus?"bonus.bin":"talk.bin");
    if(!fp)return;
    uint32 head[2],toc[3];
    if(!bulkRead(fp,head,8,0)||memcmp(head,"VCT1",4)||head[1]!=(bonus?219:604)||
       !bulkRead(fp,toc,12,8+12*id)||toc[0]>=toc[1]||toc[1]>head[1]||toc[2]<1536+1692*head[1]){
        fclose(fp);return;
    }
    Voice::file=fp;Voice::clipStart=toc[2];
    Voice::bonus=bonus;
    if(!bonus)Voice::follow=id==13?2:id==52?8:0;
    pageIndex=1024+toc[0];pageEnd=1024+toc[1];
    if(bonus&&id>13)return;
    auto movie=openData(bonus?"bonus.bin":"movies.bin");
    uint32 off=0;
    if(movie){
        if(bulkRead(movie,head,4,0)&&!memcmp(head,bonus?"VCT1":"VCM1",4)&&bulkRead(movie,&off,4,(bonus?1200:4)+4*id)&&off>=512&&off<64000000){
            Voice::video=movie;Voice::clipOffset=off;
        }else fclose(movie);
    }
}
static void bonusScene(int id){startScene(id,true);}
static void briefing(int id){startScene(id,id>=67&&id<=74);}
static void endDialogue(){
    int next=Voice::follow;
    Voice::stop();pageIndex=-1;
    if(next)bonusScene(next);
}
