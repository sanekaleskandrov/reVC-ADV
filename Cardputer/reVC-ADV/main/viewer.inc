#include "street.inc"
namespace FX {
static void update(unsigned keys,uint8_t* buffer=scratch.tiles);
static bool queued;
static unsigned keys;
}
// CPU1 streams traffic and paints the player while CPU0 draws the street.
constexpr int pw=48,ph=84,ox=120-pw/2,oy=44;
struct Pixel{uint16 depth,color;};
static_assert(sizeof(Pixel)*pw*ph<=sizeof scratch.tiles&&sizeof(Prefetch)+sizeof(Pixel)*pw*ph<=75*480);
static bool playerBusy,playerDone,playerOK;
static Pixel* playerPixels(){return reinterpret_cast<Pixel*>(prefetch+1);}
template<bool fast> static void drawHeld(){
    if(!heldModel||heldModel!=handWeapon()||unsigned(lastPose)>=376||(lastPose>=192&&lastPose<216))return;
    if(lastPose<192&&!Core::handPage(lastPose/16)){
        if constexpr(fast)playerOK=false;
        else{ready=false;error="Core hands";}
        return;
    }
    auto m=lastPose>=216?skinFrame.hand:Core::hands[lastPose%16];
    auto points=handMesh();
    for(int k=0;k<256&&points[k].rgb;k++){
        auto p=points[k];
        auto axis=[&](int i){return (m[i]*p.x+m[i+1]*p.y+m[i+2]*p.z+64*m[i+3])*(1.f/262144);};
        float u=axis(0),v=axis(4);
        float z=4.35f+orbitS*u+orbitC*v;
        if(z<.5f)continue;
        float f=invRaster(z);
        int x=int(120.5f+157.5f*bodyScale*(orbitC*u-orbitS*v)*f),y=int(51.5f+157.5f*(1.95f-axis(8))*f);
        if(x<ox||x>=ox+pw||y<oy||y>=oy+ph)continue;
        uint16 dep=uint16(12000*f),col=unpack332(p.rgb);
        col=col>>8|col<<8;
        if constexpr(fast){
            auto& out=playerPixels()[(y-oy)*pw+x-ox];
            if(dep>out.depth)out={dep,col};
        }else{
            auto& old=zBuffer[(y-37)*64+x-88];
            if(dep>old){old=dep;screen[y][x]=lit(col,dep);}
        }
    }
}
// Gait changes can join clips whose feet are in opposite phases. Keep a
// single in-between pose for that frame, reusing the not-yet-drawn pixels.
static int gaitGroup(int frame){
    if(unsigned(frame)<48)return frame/16;
    if(frame<216||frame>=296)return -1;
    constexpr int ends[]={220,228,236,248,260,272,280,296};
    for(int i=0;i<8;i++)if(frame<ends[i])return 3+i;
    return -1;
}
static bool readMovingPose(){
    int from=gaitGroup(lastPose);
    if(from<0||!Life::enabled||handWeapon()||body.hit>0||body.land>0||body.death||
       jumpHeight||punch>0||crouched)return readPose(true);
    int id=stridePose(0);
    int to=gaitGroup(id<0?motion*16+int(phase):216+id);
    if(to<0||from==to)return readPose(true);
    static_assert(sizeof pose<=sizeof(Pixel)*pw*ph);
    auto old=reinterpret_cast<int16(*)[3]>(playerPixels());
    memcpy(old,pose,vertices*6);
    if(!readPose(true))return false;
    for(int i=0;i<vertices;i++)for(int j=0;j<3;j++)
        pose[i][j]=(int(old[i][j])+pose[i][j])/2;
    // Force the unblended sample on the next frame even at low walking speed.
    betweenPoses=true;
    return true;
}
RASTER static void rasterBody(){
    auto dst=playerPixels();
    memset(dst,0,pw*ph*sizeof(Pixel));
    auto projectPoint=[](int i){
        auto p=pose[i];
        float f=invRaster((body.death?5.8f:4.35f)*4096+orbitS*p[0]+orbitC*p[1]);
        return XYZ{pw*.5f+157.5f*bodyScale*(orbitC*p[0]-orbitS*p[1])*f,51-oy+157.5f*((body.death?2.32f:1.95f)*4096-p[2])*f,12000*4096*f};
    };
    for(int k=0;k<faceCount;k++){
        auto f=unpackFace(faces[k]);
        auto a=projectPoint(f.a),b=projectPoint(f.b),c=projectPoint(f.c);
        float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if(fabsf(det)<.001f)continue;
        float inv=invRaster(det);
        int left=max(0,min(int(a.x),min(int(b.x),int(c.x)))),right=min(pw-1,max(int(a.x),max(int(b.x),int(c.x))));
        int top=max(0,min(int(a.y),min(int(b.y),int(c.y)))),bottom=min(ph-1,max(int(a.y),max(int(b.y),int(c.y))));
        for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++){
            float u=((x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x))*inv;
            float v=((y-a.y)*(b.x-a.x)-(x-a.x)*(b.y-a.y))*inv,w=1-u-v;
            if(u<0||v<0||w<0)continue;
            auto& out=dst[y*pw+x];
            int d=int(w*a.z+u*b.z+v*c.z);
            if(d<=out.depth)continue;
        // Perspective-correct UVs use the same reciprocal depth as occlusion.
        float inv=invRaster(w*a.z+u*b.z+v*c.z);
        float wa=w*a.z*inv,wb=u*b.z*inv,wc=v*c.z*inv;
        int tx=int(wa*uv[f.a].u+wb*uv[f.b].u+wc*uv[f.c].u)>>8&127;
        int ty=int(wa*uv[f.a].v+wb*uv[f.b].v+wc*uv[f.c].v)>>8&127;
            out={uint16(d),tex[ty*128+tx]};
        }
    }
}
static void paintPlayer(){
    playerOK=readMovingPose();
    if(!playerOK)return;
    rasterBody();
    drawHeld<true>();
}
#ifdef ESP_PLATFORM
static TaskHandle_t animator;
static SemaphoreHandle_t painted;
static void animationTask(void*){
    for(;;){
        if(ulTaskNotifyTake(pdTRUE,portMAX_DELAY)==2){
            shadeRows(45,90);
            xSemaphoreGive(painted);
            continue;
        }
        flushDisplay();
        // The vehicle prefetch space is still free here. Stream one effects
        // buffer before loading meshes without touching CPU0's tile scratch.
        if(FX::queued){FX::update(FX::keys,prefetch->mesh);FX::queued=false;}
        preload();
        if(driver<0&&!zoom)paintPlayer();
        xSemaphoreGive(painted);
    }
}
#endif
static void lightScene(){
#ifdef ESP_PLATFORM
    if(animator){
        xTaskNotify(animator,2,eSetValueWithOverwrite);
        shadeRows(0,45);
        xSemaphoreTake(painted,portMAX_DELAY);
        return;
    }
#endif
    shadeRows(0,90);
}
static void startPlayer(){
    dataReady=playerDone=false;
    if(!fastMode||(driver<0&&!playerTexture()))return;
#ifdef ESP_PLATFORM
    if(!painted)painted=xSemaphoreCreateBinary();
    if(!animator&&painted)xTaskCreatePinnedToCore(animationTask,"pose",4096,nullptr,3,&animator,1);
    if(!animator)return;
    xTaskNotifyGive(animator);
#else
    preload();if(driver<0&&!zoom)paintPlayer();
#endif
    playerBusy=true;
}
static void syncActors(){
    if(!playerBusy){flushDisplay();return;}
#ifdef ESP_PLATFORM
    xSemaphoreTake(painted,portMAX_DELAY);
#endif
    playerBusy=false;dataReady=true;
}
static void finishPlayer(){
    syncActors();
    if(!dataReady||driver>=0||playerDone||zoom)return;
    playerDone=playerOK;
    if(playerOK)memcpy(scratch.tiles,playerPixels(),pw*ph*sizeof(Pixel));
    else{ready=false;error="Pose or core hands";}
}
static void render(){
    // Physics and SD reads can run during all nine DMA strips. Only the
    // top four strips have to finish before the world buffer is reused.
    flushDisplay(5);
    if(ready)startPlayer();
    if(ready)drawStreet();
    finishPlayer();
    if(ready&&(driver>=0||zoom))return;
    if(ready&&playerDone){
        auto p=reinterpret_cast<Pixel*>(scratch.tiles);
        for(int y=oy;y<oy+ph;y++)for(int x=ox;x<ox+pw;x++,p++){
            if(p->depth>zBuffer[(y*2/3)*160+x*2/3])screen[y][x]=lit(p->color,p->depth);
        }
        markTime(7);return;
    }
    if(!ready||!readPose()){memset(screen,0,sizeof screen);return;}
    markTime(6);
    for(int i=0;i<vertices;i++){
        auto p=pose[i];
        float d=(body.death?5.8f:4.35f)+p[1]/4096.f;
        screenPoints[i]={120+157.5f*bodyScale*(p[0]/4096.f)/d,51+157.5f*((body.death?2.32f:1.95f)-p[2]/4096.f)/d,12000/d};
    }
    // Copy the central depth strip in place. Source rows are always ahead.
    for(int y=37;y<135;y++)for(int x=88;x<152;x++)
        zBuffer[(y-37)*64+x-88]=zBuffer[(y*2/3)*160+x*2/3];
    for(int idx=0;idx<faceCount;idx++){
        auto f=unpackFace(faces[idx]);
        auto a=screenPoints[f.a],b=screenPoints[f.b],c=screenPoints[f.c];
        float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if(fabsf(det)<.001f)continue;
        int right=min(151,int(max({a.x,b.x,c.x}))),bottom=min(134,int(max({a.y,b.y,c.y})));
        float inv=1.f/det;
        for(int y=max(37,int(min({a.y,b.y,c.y})));y<=bottom;y++)
        for(int x=max(88,int(min({a.x,b.x,c.x})));x<=right;x++){
            float u=((x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x))*inv;
            float v=((y-a.y)*(b.x-a.x)-(x-a.x)*(b.y-a.y))*inv,w=1-u-v;
            if(u<0||v<0||w<0)continue;
            int d=int(w*a.z+u*b.z+v*c.z);
            if(d<=zBuffer[(y-37)*64+x-88])continue;
            zBuffer[(y-37)*64+x-88]=d;
            int tx=int(w*uv[f.a].u+u*uv[f.b].u+v*uv[f.c].u)>>8&127;
            int ty=int(w*uv[f.a].v+u*uv[f.b].v+v*uv[f.c].v)>>8&127;
            screen[y][x]=lit(tex[ty*128+tx],d);
        }
    }
    drawHeld<false>();
    markTime(7);
}
static void text(int y,const char* s,uint16 col=0xffff,int left=139){
    constexpr uint8_t chars[][5]={
        {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
        {127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
        {127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
        {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
        {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},
        {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},
        {39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30}};
    for(int x=left;*s&&x<=235;s++,x+=6){
        int c=*s;if(c>='a'&&c<='z')c-=32;
        int i=c>='A'&&c<='Z'?c-'A':c>='0'&&c<='9'?26+c-'0':-1;
        if(i<0)continue;
        for(int a=0;a<5;a++)for(int b=0;b<7;b++)if(chars[i][a]&(1<<b))screen[y+b][x+a]=col;
    }
}
#include "story.inc"
#include "effects.inc"
#include "mods.inc"
static bool typing;
static char command[32];
static constexpr char letters[]=" 1234567890   " " QWERTYUIOP   " "  ASDFGHJKL   " "   ZXCVBNM    ";
static char recent[32];
static float codeTime;
static unsigned deferred;
static const char* shortCode;
static void resetCode(){
    recent[0]=0;codeTime=0;deferred=0;shortCode=nullptr;
}
static void activate(const char* code){
    message(applyCode(code)?"CHEAT ACTIVATED":"CODE UNAVAILABLE");
    resetCode();
}
// Match the longest suffix that is still a possible code. Numbered vehicles
// and ambiguous prefixes (GETTHEREFAST...) can also be entered with '\'.
static bool quickCode(char ch){
    shortCode=nullptr;
    int n=strlen(recent);
    if(n>=30){resetCode();n=0;}
    recent[n++]=ch;recent[n]=0;
    for(int skip=0;skip<n;skip++){
        bool prefix=false;
        int len=n-skip;
        for(auto text:codes){
            if(strncmp(text,recent+skip,len))continue;
            if(!text[len])shortCode=text;
            else prefix=true;
        }
        if(shortCode&&!prefix){activate(shortCode);return true;}
        if(!prefix)continue;
        if(skip)for(int i=0;i<=len;i++)recent[i]=recent[i+skip];
        // P and R must not save or restart the stage in the middle of a code.
        deferred=len==1?(ch=='P'?SaveGame:ch=='R'?Reset:0):0;
        codeTime=deferred?.65f:1.55f;
        return deferred||len>=3||(len==2&&ch!='W'&&ch!='A'&&ch!='S'&&ch!='D');
    }
    resetCode();return false;
}
bool typeKey(int index){
    if(!ready||body.death||pausePage>=0||pageIndex>=0||Room::id>=0){resetCode();return false;}
    if(index==27||index==0||index==41||index==13){
        resetCode();
        if(!typing&&index!=27)return false;
        if(!typing){typing=true;command[0]=0;return true;}
        if(index==13){
            if(*command)command[strlen(command)-1]=0;
            return true;
        }
        typing=false;
        if(index==41)activate(command);
        return true;
    }
    if(!typing){
        if(unsigned(index)<56&&letters[index]>='A')return quickCode(letters[index]);
        resetCode();return false;
    }
    int n=strlen(command);
    if(unsigned(index)<56&&letters[index]!=' '&&n<30){command[n]=letters[index];command[n+1]=0;}
    return true;
}
void bootError(const char* reason){
    flushDisplay();
    memset(screen,0,sizeof screen);
    text(36,"REVC  START ERROR",0x3ff8,14);
    text(62,reason,0xffff,14);
    text(98,"CHECK SD AND RESTART",0xff07,14);
}
const char* gameStatus(){return error?error:typing?"CODE":pausePage>=0?"PAUSE":pageIndex>=0?"VOICE":ready?"PLAY":"SCM";}
static float fpsTime;
static int fpsFrames,fpsTenths;
static float benchYaw;
bool beginBenchmark(){
    if(!ready||stage!=Hotel||driver>=0||pausePage>=0)return false;
    pageIndex=-1;Voice::stop();benchYaw=yaw;fpsFrames=0;fpsTime=0;
    return true;
}
bool rotateBenchmark(int frame){
    if(!ready||stage!=Hotel||pausePage>=0||driver>=0)return false;
    yaw=frame>=64?benchYaw:benchYaw+frame*.09817477f;
    return frame<64;
}
static void showFps(float dt){
#ifndef ESP_PLATFORM
    // The test runner advances a simulated clock.
    return;
#endif
    if(fpsFrames)fpsTime+=dt;
    if(fpsTime>=1){
        fpsTenths=int(fpsFrames*10.f/fpsTime+.5f);
        fpsTime=0;fpsFrames=0;
    }
    fpsFrames++;
    if(!fpsOn||!fpsTenths)return;
    char msg[16];
    snprintf(msg,sizeof msg,"%d %d FPS",fpsTenths/10,fpsTenths%10);
    shadowText(4,84,msg,cyan);
    screen[90][4+(fpsTenths>=100?14:8)]=cyan;
}
void tick(unsigned keys,float dt){
    static bool boot=true;
    if(boot){script.run();boot=false;}
    else if(script.waiting){
        uint32 elapsed=uint32(clamp(dt,0.f,1.f)*1000);
        if(script.waitMs>elapsed)script.waitMs-=elapsed;
        else script.execute();
    }
    if(script.waiting){loading(55);return;}
    static bool checked=false;
    if(!checked){
        checked=true;releaseNodes();progress(65);enterStreet();
        progress(81);
        if(ready&&readStory()){
            if(!Core::resident())storyFail("Core cars");
            else{streetItems();Chapters::init();restartStage(resumeStage());}
        }
        if(ready){initGeometryCache();Mods::start();}
        if(ready){progress(95);if(stage==Hotel)dialogue(0);}
    }
    if(!ready){bootError(error?error:"INIT FAILED");return;}
    if(body.death||pausePage>=0||pageIndex>=0||Room::id>=0)resetCode();
    else if(codeTime>0&&(codeTime-=clamp(dt,0.f,.2f))<=0){
        if(shortCode)activate(shortCode);
        else{keys|=deferred;resetCode();}
    }
    // Measure real keyboard time, independent of the speed cheats.
    keys=runGesture.update(keys,dt,!typing&&pausePage<0&&pageIndex<0&&driver<0&&Room::seconds<=0);
    if(typing){
        flushDisplay();
        FX::stop();
        for(int y=39;y<96;y++)fill_n(screen[y],240,0);
        shadowText(9,45,"CHEAT CODE    ENTER APPLY   ESC BACK",pink);
        shadowText(9,62,command);
        const char* hint="CAR1  BIKE1  AIR1  BOAT1  SPECIAL1";
        if(*command)for(auto code:codes)if(!strncmp(code,command,strlen(command))){hint=code;break;}
        shadowText(9,80,hint,cyan);fpsFrames=0;fpsTime=0;return;
    }
    if(keys&Pause)flushDisplay();
    if(pauseInput(keys)){FX::stop();fpsFrames=0;fpsTime=0;return;}
    markTime(-1);
    if(ready&&!(keys&Map))storyTick(keys,dt*gameSpeed);
    orbitCamera(pageIndex<0?keys:0,dt);
    if(ready&&pageIndex>=0){FX::stop();flushDisplay();fpsFrames=0;fpsTime=0;Voice::frame(dt);return;}
    if(Voice::current>=0||Voice::file)Voice::stop();
    if(ready&&Room::id<0&&!body.death)Mods::run(keys,dt);
    markTime(0);
    FX::queued=ready&&driver>=0&&fastMode&&FX::file;
    FX::keys=keys;
    bool queued=FX::queued;
#if defined(VC_RAM) && defined(__XTENSA__)
    FX::update(keys);
#endif
    render();
    if(ready&&body.death){
        FX::queued=false;FX::update(0);
        if(body.death>.55f){
            for(auto& row:screen)for(auto& p:row)p=(p&0xdef7)>>1;
            shadowText(102,57,"WASTED",pink);
        }
        return;
    }
    if(ready){hud();if(!queued||FX::queued)FX::update(keys);}
    FX::queued=false;
    if(ready&&tipsOn&&driver>=0){
        char speedText[20];snprintf(speedText,sizeof speedText,"%d KM H  F EXIT",int(fabsf(speed)*3.6f));
        shadowText(139,121,speedText);
    }else if(ready&&tipsOn&&Room::id<0&&nearbyCar()>=0)shadowText(161,121,"F ENTER CAR");
    if(ready&&!(keys&Map)){guide();showFps(dt);markTime(8);return;}
    for(int y=0;y<135;y++)fill(screen[y]+135,screen[y]+240,0);
    char msg[40];
    text(6,"REVC  SCM TEST",0xff07);
    text(23,script.name);
    snprintf(msg,sizeof msg,"PC %u",unsigned(script.at));text(37,msg);
    snprintf(msg,sizeof msg,"OPS %u",unsigned(script.count));text(51,msg);
    snprintf(msg,sizeof msg,"TIME %02d %02d",script.hour,script.minute);text(65,msg);
    text(82,error?error:"ADAPTED",0x10fc);
    snprintf(msg,sizeof msg,"OP %04X",unsigned(script.cmd));text(96,msg);
    snprintf(msg,sizeof msg,"CELL %d",currentCell);text(117,msg,0xff07);
}
