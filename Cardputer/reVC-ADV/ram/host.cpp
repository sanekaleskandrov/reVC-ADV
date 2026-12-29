// Exercise the actual generated game code using the RAM framebuffer layout.
#include "game.cpp"
#include "roadtest.inc"
#undef printf
#undef snprintf
static int localeId;
int systemLocale(){return localeId;}
void flushDisplay(int){}
void progress(int pct){loading(pct);}
void voiceEvent(int){}
bool playSamples(const int16_t*,int){return true;}
static bool busy;
static int peak;
static FILE* mixOut;
int effectSamples(const int16_t* p,int n){
    if(busy)return 0;
    if(mixOut)fwrite(p,4,n,mixOut);
    for(int i=0;i<n;i++)peak=max(peak,abs(int(p[2*i])));
    return n;
}
static void capture(const char* name){
    auto fp=fopen(name,"wb");
    if(!fp)abort();
    fwrite(screen,sizeof screen,1,fp);fclose(fp);
}
static int trafficTest(bool preview){
    restartStage(Hotel);script.hour=12;weather=0;fpsOn=false;
    int live=0,bikes=0,moving=0;
    for(int k=0;k<cars;k++){
        auto& a=actors[k];
        if(!a.active||a.parked)continue;
        live++;bikes+=rideKind(a.model)==1;
        if(rideKind(a.model)>1||catalogId(a.model)>=82)return 49;
    }
    if(preview){
        yaw=.77f;tick(0,.05f);capture("BinDeck/traffic.rgb");
        auto& bike=actors[2];
        if(bike.active){
            float dx=bike.x-px,dy=bike.y-py;
            yaw=atan2f(dx,dy);render();capture("BinDeck/bike.rgb");
        }
    }
    for(int i=0;i<200;i++){
        updateActors(.1f);
        for(int k=0;k<cars;k++){
            auto& a=actors[k];
            if(!a.active||a.parked)continue;
            if(!isfinite(a.x)||!isfinite(a.y)||a.speed<0||a.speed>30)return 50;
            moving+=a.speed>1;
        }
        if(preview&&i==189){yaw=.78f;render();capture("BinDeck/flow.rgb");}
    }
    printf("Traffic: %d active drivers, %d motorcycles at spawn; %d moving vehicle ticks / 20 seconds\n",live,bikes,moving);
    if(live<7||!bikes||moving<1000)return 51;
    restartStage(Hotel);
    fill_n(actors,ARRAY_SIZE(actors),Actor{});
    auto& car=actors[1];auto& walker=actors[cars];
    car=place({px,py-6,foot},0);car.parked=false;car.speed=7;
    walker=place({px-2.2f,py,foot},Ped::wmyst);walker.parked=false;walker.speed=1.3f;
    if(!Life::waitForGap(walker,5,0,5)||walker.state!=Life::Watch)return 52;
    car.y=py+5;
    if(Life::waitForGap(walker,5,0,5))return 53;
    auto type=[](const char* text){
        for(;*text;text++){
            int i=0;while(i<56&&letters[i]!=*text)i++;
            if(i==56)abort();
            typeKey(i);
        }
    };
    health=7;type("ASPIRINE");
    if(health!=maxHealth()||deferred||typing)return 54;
    type("YOUWONTTAKEMEALIVE");if(wanted<2)return 55;
    type("LEAVEMEALONE");if(wanted)return 56;
    type("GETTHEREFASTINDEED");
    if(!actors[1].active||rideId(actors[1].model)!=8)return 57;
    typeKey(27);type("BIKE2");typeKey(13);type("1");
    if(preview){tick(0,.05f);capture("BinDeck/code.rgb");}
    typeKey(41);
    if(typing||rideId(actors[1].model)!=71||catalogId(actors[1].model)!=76)return 58;
    if(preview){
        actors[1].parked=false;actors[1].angle=1.3f;actors[1].x+=2;
        render();capture("BinDeck/pcj600.rgb");
    }
    puts("PASS cross-traffic prediction, direct and edited cheat codes, garage model IDs");
    restartStage(Hotel);
    return 0;
}
static unsigned allocated;
void* bootGraphPage(unsigned page){
    alignas(16) static uint8_t pages[2][16384];
    return pages[page];
}
void* cacheAlloc(size_t n){
    alignas(16) static uint8_t pool[3*sizeof(FastCell)];
    if(n!=sizeof(FastCell)||n+allocated>sizeof pool)return nullptr;
    allocated+=n;
    return pool+allocated-n;
}
static uint8_t saves[2][512];
int testBank;
FILE* testSaveFile(){
    auto fp=tmpfile();
    if(!fp)return nullptr;
    if(fwrite(saves,sizeof saves,1,fp)!=1){fclose(fp);return nullptr;}
    rewind(fp);
    return fp;
}
bool saveRecord(int slot,const void* c,const void* inv,bool en){
    if(unsigned(slot)>1)return false;
    memcpy(saves[slot],c,16);memcpy(saves[slot]+16,inv,160);
    memcpy(saves[slot]+176,en?"VCEN":"VCRU",4);return true;
}
int main(int argc,char** argv){
    if(argc>1)testBank=!strcmp(argv[1],"missing")?1:!strcmp(argv[1],"damaged")?2:0;
    tick(0,0);
    for(int k=0;k<12&&script.waiting;k++)tick(0,.1f);
    if(!ready||pageIndex!=0||!Voice::video){printf("Boot: %s\n",gameStatus());return 1;}
    for(int i=0;i<30;i++)tick(0,.04f);
    tick(Hand,.05f);tick(0,.05f);
    Actor ped{};ped.model=Ped::cop;
    if(testBank){
        if(!ready||!playerOK||error||drawPedMesh(ped,0,-1.95f,5))return 19;
        for(int i=0;i<30;i++)tick(Gas,.07f);
        if(!ready||!playerOK||error)return 20;
        printf("PASS %s ped3d.bin: compatibility mode\n",argv[1]);
        return 0;
    }
    if(!ready||pageIndex>=0||!playerOK||lastPose<0)return 2;
    for(int i=0;i<Ped::count;i++){
        ped.model=i;ped.angle=i*.05f;
        memset(zBuffer,0,sizeof zBuffer);
        if(!drawPedMesh(ped,0,-1.95f,4))return 25;
        unsigned lo=65535,hi=0,pixels=0;
        for(unsigned d:zBuffer)if(d){lo=min(lo,d);hi=max(hi,d);pixels++;}
        if(hi-lo<40||pixels<80)return 26;
    }
    puts("PASS 132 indexed 3D pedestrian meshes with per-pixel depth");
    int traffic=trafficTest(argc>1&&!strcmp(argv[1],"preview"));
    if(traffic)return traffic;
    if(argc>1&&!strcmp(argv[1],"preview")){
        restartStage(Hotel);script.hour=12;fpsOn=false;
        tick(0,.07f);
        capture("BinDeck/walk.rgb");
        for(int i=0;i<3;i++){
            float d=2.3f+i,side=(i-1)*1.8f;
            actors[cars+i]=place({px+d*sinf(yaw)+side*cosf(yaw),py+d*cosf(yaw)-side*sinf(yaw),foot},i==0?Ped::cop:i);
            actors[cars+i].angle=yaw+2.4f+i*.65f;
        }
        render();capture("BinDeck/crowd.rgb");
        for(int i=1;i<=16;i++){
            orbitCamera(LookRight,3.14159265f/(16*2.35f));render();
            if(i==8)capture("BinDeck/side.rgb");
            if(i==16)capture("BinDeck/front.rgb");
        }
        for(int i=0;i<6;i++)orbitCamera(0,.15f);
        if(fabsf(orbit)>.0001f)return 48;
        tick(Use,.07f);
        if(driver<0)return 10;
        for(int i=0;i<21;i++)tick(Gas,.07f);
        for(int i=0;i<6;i++)tick(Gas|Right,.07f);
        capture("BinDeck/drive.rgb");
        for(int i=0;i<6;i++)orbitCamera(LookRight,.1f);
        render();capture("BinDeck/car-side.rgb");
        if(!getModel(driver,10))return 46;
        actors[driver].model=driver+cars;
        FX::stop();siren=true;mixOut=fopen("BinDeck/mix.pcm","wb");
        for(int i=0;i<80;i++){
            speed=i*.25f;box.gear=1+i/32;
            if(i==52)effect(18);
            FX::update(i>50?Gas|Hand:Gas);
        }
        if(mixOut)fclose(mixOut);
        printf("PASS render preview, audio peak %d\n",peak);
        return ready&&!error?0:47;
    }
    for(int i=0;i<13;i++){
        if(!outfit(i))return 3;
        tick(0,.07f);
        if(!ready||!playerOK||lastPose<0)return 4;
    }
    for(unsigned i=0;i<ARRAY_SIZE(doors);i++){
        if(!Room::enter(i))return 5;
        tick(Right,.05f);
        if(!ready||error||Room::id!=int(i))return 23;
        Room::close();
    }
    restartStage(Hotel);
    for(int w=0;w<=32;w++){
        equipped=w;
        tick(0,.07f);
        if(!ready||!playerOK||lastPose<0||(w&&heldModel!=w))return 16;
    }
    equipped=0;bodyScale=.7f;tick(0,.07f);
    if(!ready||!playerOK)return 17;
    bodyScale=1;tick(0,.07f);
    if(!ready||!playerOK)return 18;
    puts("PASS live mesh, 32 weapons and scale changes");
    if(!beginBenchmark())return 6;
    for(int i=0;i<64;i++){rotateBenchmark(i);tick(0,.07f);if(!ready||error)return 7;}
    tick(Pause,.07f);tick(0,.07f);tick(Brake,.07f);tick(Start,.07f);
    if(pausePage!=1||!menuLoaded)return 8;
    tick(Pause,.07f);tick(0,.07f);tick(Pause,.07f);tick(0,.07f);
    if(pausePage!=-1||!ready)return 9;
    tick(Use,.07f);
    if(driver<0)return 10;
    auto& car=actors[driver];
    auto initial=box;float angle=yaw;
    float normal=0;
    for(int pass=0;pass<2;pass++){
        speed=17;box={};yaw=angle;
        for(int k=0;k<28;k++)dynamics(car,Right|(pass?Hand:0),.02f);
        float side=fabsf(box.slip+rig(car.model).mounts[1].y*box.spin);
        if(!pass)normal=side;
        if(!isfinite(speed)||fabsf(box.cameraLag)>.311f||!box.extension||
           (pass&&side<normal+1))return 27;
    }
    puts("PASS grip vs handbrake, bounded chase camera");
    box=initial;speed=0;yaw=angle;
    int model=car.model;
    auto oldRecord=fleet[driver];
    if(!getModel(driver,10))return 46;
    car.model=cars+driver;
    FX::stop();siren=true;speed=9;box.gear=1;peak=0;
    for(int i=0;i<60;i++){
        if(i==15)effect(18);
        FX::update(Gas|Hand);
        auto& c=FX::channels;
        if(!c[0].id||c[1].id!=27||c[2].id!=25||(i==15&&c[3].id!=18))return 28;
        if(i==35&&c[1].offset<40000*256)return 29;
        if(i==0){
            int before=c[1].offset;busy=true;FX::update(Gas|Hand);busy=false;
            if(c[1].offset!=before)return 42;
        }
    }
    if(peak<1000||peak>=32767)return 43;
    printf("PASS four sound layers, long siren, DMA backpressure; peak %d\n",peak);
    siren=false;FX::stop();car.model=model;fleet[driver]=oldRecord;speed=0;box=initial;
    for(int i=0;i<96;i++)tick(Gas,.07f);
    if(!ready||error)return 11;
    tick(Use,.07f);tick(0,.07f);
    if(!ready||error||driver>=0||!playerOK||lastPose<0)return 24;
    FX::stop();motion=2;phase=3;FX::update(Gas);
    int left=FX::channels[3].id;phase=11;FX::update(Gas);
    if(left<42||left>46||FX::channels[3].id==left)return 44;
    jumpHeight=.3f;phase=0;FX::update(Gas);
    if(FX::channels[3].offset&&FX::channels[3].offset<=1280*274)return 45;
    jumpHeight=0;FX::stop();
    puts("PASS running contacts and airborne suppression");
    int result=roadTest();
    if(result)return 30+result;
    puts("PASS 21 rooms, car exit, driver survives collision, patrol after second kill");
    for(int i=0;i<=243;i++){
        restartStage(i);
        tick(0,.065f);
        if(!ready||error){printf("Stage %d %s\n",i,gameStatus());return 12;}
    }
    restartStage(243);
    px=235;py=-1277.5f;yaw=-1.57079633f;foot=11;
    if(!loadCell(cellFor(px,py)))return 13;
    for(int i=0;i<100;i++)tick(Gas,.075f);
    if(!ready||Room::id!=0||!Room::lobby||px>=225)return 14;
    for(int i=0;i<110&&Room::id==0;i++)tick(Brake,.075f);
    if(!ready||Room::id>=0||px<230.5f)return 15;
    puts("PASS RAM layout: intro, 13 skins, interiors, 64 angles, map, drive, 244 stage starts, lobby");
    saveSerial=0;english=false;streetMoney=152;checkpoint();
    restartStage(Ken);english=true;streetMoney=384;checkpoint();
    english=false;streetMoney=0;
    if(resumeStage()!=Ken||!english||saveSerial!=2||streetMoney!=384)return 21;
    localeId=2;loadLanguage();
    if(english||resumeStage()!=Ken||english||saveSerial!=2||streetMoney!=384)return 121;
    localeId=1;loadLanguage();
    if(!english||resumeStage()!=Ken||!english||saveSerial!=2||streetMoney!=384)return 122;
    localeId=0;
    saves[0][57]^=32;
    if(resumeStage()!=243||english||saveSerial!=1||streetMoney!=152)return 22;
    puts("PASS alternating RAM saves, language, corrupt newer sector fallback");
}
