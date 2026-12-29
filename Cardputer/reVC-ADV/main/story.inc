// Adapted exterior stages for this specific 1,269,133-byte PC script.
// The cinematic sections use GXT pages; no general-purpose mission scheduler yet.
// Values 0..5 are also valid City checkpoints: 5 was free roam after LAW_1.
enum Stage{Hotel,Ken,Tailor,Yacht,Club,Ken2,Malibu,Chef,Phone,LanceCar,Ammo,ReturnHotel,
           Ken3,Hammer,JuryA,JuryB,Ken4,Overalls,Workers,Vans,
           Cortez1,Penthouse,Gonzalez,Respray,Cortez2,Mall,Courier,Chips,Deliver,Cortez3,
           Rifle,Deal,Lookout,Defend,Thief,Case,Diaz,Passed};
static int score,progressMade;
struct RouteCursor{
    int x,y;
    RouteCursor():x(originPoints[min(stage,int(Passed)-1)][0]),y(originPoints[min(stage,int(Passed)-1)][1]){}
    void move(int i){
        if(!ready)return;
        if(!Core::routePage(stage)){ready=false;error="Core route";return;}
        unsigned j=i-routeStart[stage];if(j>=sizeof Core::route)return;
        auto d=directions[Core::route[j]];x+=d[0];y+=d[1];
    }
};
static bool saveWarning;
static char passedName[9];
struct Target{float x,y,z,rx,ry,rz;uint32 pc;};
static Target goals[Passed];
static uint16 pages[14];
constexpr int pageOffset=4+sizeof pages;
static int pageIndex=-1,pageEnd;
static uint8_t caption[60][28];
static bool english;
static bool readEnglish(void* dst,int size,int offset){
    auto fp=openData("english.bin");
    if(!fp)return false;
    uint32 magic;
    bool ok=sized(fp,2560+1080*sizeof caption)&&bulkRead(fp,&magic,4,0)&&
            !memcmp(&magic,"VEN1",4)&&bulkRead(fp,dst,size,offset);
    fclose(fp);
    return ok;
}
static bool englishPage(int n){
    return english&&unsigned(n)<1080&&readEnglish(caption,sizeof caption,2560+n*sizeof caption);
}
static unsigned held;
static float noticeTime;
static const char* notice;
static const char* objectives[]={"OCEAN VIEW","KEN ROSENBERG","RAFAELS","YACHT","POLE POSITION",
    "KEN 2","MALIBU","E HIT CHEF","E TAKE PHONE","INFERNUS","AMMU NATION","OCEAN VIEW",
    "KEN 3","E TAKE HAMMER","E HIT ADMIRAL","E HIT SENTINEL","KEN 4","RAFAELS","E HIT WORKERS","E HIT VANS",
    "CORTEZ 1","PENTHOUSE","E GONZALEZ","PAY N SPRAY","CORTEZ 2","MALL","E COURIER","E TAKE CHIPS",
    "GIVE CHIPS","CORTEZ 3","E TAKE RIFLE","DEAL","LOOKOUT","E DEFEND DIAZ","E STOP THIEF","E TAKE CASE","DIAZ"};
static_assert(ARRAY_SIZE(objectives)==Passed&&ARRAY_SIZE(routeStart)==Passed+1);
static Target workers[4],vans[3],jurors[2],pursuers[3];
static void message(const char* line){notice=line;noticeTime=4;}
static bool storyFail(const char* msg){ready=false;error=msg;return false;}
static bool openScm(){
    S::file=openData("main.scm");
    S::base=~0u;S::end=0;
    return S::file||storyFail("Story SCM");
}
static bool endScm(){
    fclose(S::file);S::file=nullptr;
    if(error)ready=false;
    return !error;
}
static void expectOp(uint32& pc,int op){
    if(uint16(S::Read2BytesFromScript(&pc))!=op)fail("Story opcode");
}
static void setGlobal(uint32 pc,int op){
    expectOp(pc,op);script.ip=pc;
    uint32 d=script.dest();script.CollectParameters(&script.ip,1);
    if(!error)vars[d]=ScriptParams[0];
}
static void readTarget(int index,uint32 pc,int opcode){
    goals[index].pc=pc;expectOp(pc,opcode);
    script.CollectParameters(&pc,8);
    if(ScriptParams[0]!=0)fail("Goal player");
    auto& t=goals[index];
    memcpy(&t,ScriptParams+1,24);
    if(!(fabsf(t.x)<1984&&fabsf(t.y)<1984&&fabsf(t.z)<100&&t.rx>0&&t.ry>0&&t.rz>0))fail("Bad goal");
}
static Target location(uint32 pc,int op,int id=0){
    uint32 start=pc;
    expectOp(pc,op);
    int skip=op==COMMAND_CREATE_CHAR?2:op==COMMAND_CREATE_CAR||op==COMMAND_SET_CHAR_COORDINATES?1:0;
    script.CollectParameters(&pc,skip+3);
    if(skip&&ScriptParams[skip-1]!=id)fail("Story model");
    auto p=ScriptParams+skip;
    Target t={scalar(p[0]),scalar(p[1]),scalar(p[2]),3,3,3,start};
    if(!(fabsf(t.x)<1984&&fabsf(t.y)<1984&&fabsf(t.z)<100))fail("Bad location");
    return t;
}
static bool readStory(){
    FILE* fp=openData("story.bin");
    char magic[4];
    bool ok=fp&&fread(magic,1,4,fp)==4&&!memcmp(magic,"GXT3",4)&&
        fread(pages,1,sizeof pages,fp)==sizeof pages&&pages[0]==0&&sized(fp,pageOffset+pages[13]*sizeof caption);
    if(fp)fclose(fp);
    for(int j=0;j<13;j++)if(pages[j]>=pages[j+1])ok=false;
    if(!ok)return storyFail("Story data");
    if(!openScm())return false;
    if(S::word(script.missionTable+8)!=249713||S::word(script.missionTable+12)!=251589)fail("Story version");
    // The four mainland restarts are installed by a later script.
    for(uint32 pc=433115;pc<433203&&!error;){
        int kind=(pc-433115)/22%2;
        expectOp(pc,kind?COMMAND_ADD_POLICE_RESTART:COMMAND_ADD_HOSPITAL_RESTART);
        script.CollectParameters(&pc,4);
        if(numRestarts[kind]>=16){fail("Restart table");break;}
        auto& r=restarts[kind][numRestarts[kind]++];
        memcpy(&r,ScriptParams,16);
        if(!(fabsf(r.pos[0])<1984&&fabsf(r.pos[1])<1984&&fabsf(r.heading)<=360))fail("Restart point");
    }
    // Ocean View exterior trigger. The original interior is not in the outdoor mesh.
    readTarget(Hotel,74316,COMMAND_LOCATE_PLAYER_ANY_MEANS_3D);
    readTarget(Ken,45631,COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    // Read the three LAWYER1 addresses without modifying live MAIN globals yet.
    int32 old[9];
    for(int i=0;i<9;i++){
        int j=(i<3?396:i<6?8452:8440)/4+i%3;
        old[i]=vars[j];setGlobal(253675+10*i,COMMAND_SET_VAR_FLOAT);
    }
    readTarget(Tailor,253835,0x8000|COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    readTarget(Yacht,255218,0x8000|COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    readTarget(Club,261967,0x8000|COMMAND_LOCATE_STOPPED_PLAYER_ANY_MEANS_3D);
    readTarget(Overalls,289848,COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    for(int i=0;i<9;i++)vars[(i<3?396:i<6?8452:8440)/4+i%3]=old[i];
    for(int i=0;i<3;i++){
        constexpr uint32 starts[]={264557,278114,287341};
        if(S::word(script.missionTable+16+4*i)!=starts[i])fail("Lawyer version");
        constexpr int offices[]={Ken2,Ken3,Ken4};
        readTarget(offices[i],45805+i*186,COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
        pursuers[i]=location(271574+79*i,COMMAND_CREATE_CHAR,111);
        vans[i]=location(291261+33*i,COMMAND_CREATE_CAR,213);
    }
    readTarget(Malibu,266067,0x8000|COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    readTarget(Chef,269763,COMMAND_LOCATE_PLAYER_ANY_MEANS_3D);
    goals[Phone]=goals[Chef];goals[Phone].pc=269901;goals[Phone].rx=goals[Phone].ry=1.8f;
    goals[LanceCar]=location(271455,COMMAND_CREATE_CAR,141);
    readTarget(Ammo,273905,0x8000|COMMAND_LOCATE_STOPPED_PLAYER_ANY_MEANS_3D);
    goals[ReturnHotel]=location(275767,COMMAND_ADD_BLIP_FOR_COORD);
    goals[Hammer]=location(280010,COMMAND_CREATE_CHAR,27);
    goals[JuryA]=location(280745,COMMAND_CREATE_CAR,175);
    goals[JuryB]=location(280859,COMMAND_CREATE_CAR,135);
    jurors[0]=location(280645,COMMAND_CREATE_CHAR,16);
    jurors[1]=location(285538,COMMAND_CREATE_CHAR,42);
    goals[Workers]=location(289612,COMMAND_ADD_BLIP_FOR_COORD);
    for(int i=0;i<4;i++)workers[i]=location(289905+55*i,COMMAND_CREATE_CHAR,112+i%2);
    goals[Vans]=vans[0];
    for(int i=0;i<3;i++){
        constexpr int yacht[]={Cortez1,Cortez2,Cortez3};
        constexpr uint32 starts[]={299107,308675,318830};
        if(S::word(script.missionTable+28+4*i)!=starts[i])fail("Cortez version");
        readTarget(yacht[i],46363+i*174,COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    }
    goals[Penthouse]=location(301608,COMMAND_ADD_BLIP_FOR_COORD);
    goals[Gonzalez]=location(304847,COMMAND_SET_CHAR_COORDINATES,0);
    readTarget(Respray,307867,COMMAND_LOCATE_PLAYER_ANY_MEANS_3D);
    goals[Mall]=location(310288,COMMAND_CREATE_CHAR,110);
    goals[Mall].z=9.5f;
    goals[Courier]=location(312403,COMMAND_CREATE_CAR,191);
    goals[Chips]=goals[Courier];
    readTarget(Deliver,318246,COMMAND_LOCATE_PLAYER_ON_FOOT_3D);
    for(int i=0;i<3;i++)setGlobal(318928+10*i,COMMAND_SET_VAR_FLOAT);
    for(int i=0;i<6;i++)setGlobal(319028+10*i,COMMAND_SET_VAR_FLOAT);
    uint32 gun=321886;expectOp(gun,COMMAND_CREATE_PICKUP_WITH_AMMO);script.CollectParameters(&gun,6);
    if(ScriptParams[0]!=276||ScriptParams[2]!=210)fail("Rifle pickup");
    // The single height layer has no garage ramps or stairs. Use the street entrances.
    goals[Rifle]={scalar(ScriptParams[3])+14,scalar(ScriptParams[4]),9.5f,2,2,3,321886};
    readTarget(Deal,324169,COMMAND_LOCATE_STOPPED_PLAYER_ANY_MEANS_3D);
    readTarget(Lookout,330015,COMMAND_LOCATE_STOPPED_PLAYER_ON_FOOT_3D);
    goals[Lookout].x+=2;goals[Lookout].z=10;goals[Defend]=goals[Lookout];
    goals[Thief]=location(339017,COMMAND_CREATE_CAR,198);goals[Case]=goals[Thief];
    uint32 drop=342647;expectOp(drop,COMMAND_LOCATE_STOPPED_PLAYER_ON_FOOT_2D);script.CollectParameters(&drop,6);
    goals[Diaz]={scalar(ScriptParams[1]),scalar(ScriptParams[2]),10,scalar(ScriptParams[3]),scalar(ScriptParams[4]),3,342647};
    for(uint32 pc:{269901u,280278u}){
        int id=pc==269901?258:265;
        expectOp(pc,COMMAND_CREATE_PICKUP);script.CollectParameters(&pc,2);
        if(ScriptParams[0]!=id||ScriptParams[1]!=3)fail("Pickup type");
    }
    return endScm();
}
static void showPage(){
    if(pageIndex>=1024)return; // Later captions are loaded along with their audio cue.
    if(englishPage(pageIndex))return;
    FILE* fp=openData("story.bin");
    bool ok=fp&&!fseek(fp,pageOffset+pageIndex*sizeof caption,SEEK_SET)&&fread(caption,1,sizeof caption,fp)==sizeof caption;
    if(fp)fclose(fp);
    if(!ok)storyFail("Caption read");
}
static void dialogue(int group){pageIndex=pages[group];pageEnd=pages[group+1];showPage();}
static bool outfit(int kind){
    int n=kind==2?1056:kind?1294:1153;
    if(outfitId==kind)return true;
    uint32 offset=0;
    FILE* skins=nullptr;
    if(kind>2){
        struct Entry{uint32 start;uint16 vertices,faces;} rec;
        skins=openData("skins.bin");
        uint32 magic;
        if(kind>12||!bulkRead(skins,&magic,4,0)||memcmp(&magic,"VCS1",4)||
           !bulkRead(skins,&rec,8,4+8*(kind-3))||rec.start>5000000||!rec.vertices||rec.vertices>1294||!rec.faces||rec.faces>1392){
            if(skins)fclose(skins);
            return false;
        }
        n=rec.vertices;faceCount=rec.faces;offset=rec.start;
    }
    outfitId=kind;
    roadView=nullptr;
    fclose(poseFile);lastPose=-1;
    if(!kind){
        vertices=1153;faceCount=1355;poseOffset=0;
        loadPlayer();poseFile=openData("poses.bin");
        if(error||!sized(poseFile,1153*6*64))return storyFail("Player outfit");
        return true;
    }
    poseFile=skins?skins:openData(kind==2?"work.bin":"suit.bin");
    vertices=n;if(!skins)faceCount=kind==2?1330:1392;
    poseOffset=offset+8*(vertices+faceCount)+sizeof tex;
    if((!skins&&!sized(poseFile,poseOffset+vertices*6*64))||!geometry(poseFile,offset)||
       !bulkRead(poseFile,tex,sizeof tex))return storyFail("Suit data");
    return true;
}
struct Mission{int first,done;uint32 start,flag,reward,cleanup;int cash;uint32 name,passed,progress;};
constexpr Mission missions[]={
    {Tailor,Ken2,251627,263766,263799,264444,100,251634,263806,263816},
    {Malibu,Ken3,264595,277889,277923,277955,200,264602,277931,277941},
    {Hammer,Ken4,278152,286180,286214,286258,400,278159,286222,286232},
    {Overalls,Cortez1,287379,296390,296424,296527,1000,287386,296432,296442},
    {Penthouse,Cortez2,299163,308095,308058,308104,250,299107,308066,308076},
    {Mall,Cortez3,308711,318587,318617,318660,500,308720,318625,318639},
    {Rifle,Passed,318878,345025,345055,345099,1000,318830,345075,345063}
};
static void completeMission(const Mission& m){
    setGlobal(m.flag,COMMAND_SET_VAR_INT);
    uint32 pc=m.reward;
    expectOp(pc,COMMAND_ADD_SCORE);script.CollectParameters(&pc,2);
    if(ScriptParams[0]!=0||ScriptParams[1]!=m.cash)fail("Story reward");
    if(!error)score+=ScriptParams[1];
    pc=m.passed;expectOp(pc,COMMAND_REGISTER_MISSION_PASSED);
    for(int i=0;i<8;i++)passedName[i]=S::Read1ByteFromScript(&pc);
    if(strncmp(passedName,progressMade<4?"LAW_":"COL_",4)||passedName[4]!='1'+progressMade%4||passedName[5])fail("Story name");
    pc=m.progress;expectOp(pc,COMMAND_PLAYER_MADE_PROGRESS);script.CollectParameters(&pc,1);
    if(ScriptParams[0]!=1)fail("Progress");
    progressMade++;
    setGlobal(m.cleanup,COMMAND_SET_VAR_INT);
}
static int strikes[4],remaining,health,ammo,armour;
#include "weapons.inc"
static int bullets[33];
static int handWeapon(){
    if(Room::seconds>0)return 16;
    if(kicking&&punch>0)return 0;
    return stage>=Deal&&stage<=Diaz?18:stage==JuryA||stage==JuryB?7:stage==Gonzalez?11:equipped;
}
static uint32 collected[8];
static int expenses,hiddenCount,propertyOwned;
#include "items.inc"
static void streetItems(){
#ifndef ESP_PLATFORM
    if(originalItems)return;
#endif
    for(auto& m:movedItems)pickups[m.id].pos={m.x+.5f,m.y+.5f,(m.h-32)*.25f};
    for(int i=0;i<8;i++)properties[i].price=businesses[i][0];
}
static float income[8];
static uint8_t parkedAt[7];
static uint32 fees;
static int completedJobs;
#include "shops.inc"
static uint8_t achievements;
static int maxHealth(){return achievements&16?150:100;}
static int maxArmour(){return achievements&32?150:100;}
static int businessCap(int i){return businesses[i][1]+(i==1?2500*max(0,listCount()-1):0);}
static int priceOf(int model){
    return model<8&&stage<85?-1:properties[model].price;
}
static bool found(int i){return (collected[i/32]>>(i%32))&1;}
static void checkpoint();
static void bonusScene(int id);
static void endDialogue();
static void own(int i){
    auto& p=pickups[i];
    if(p.kind==-1){
        int bonus=hiddenCount==99?100100:100;
        bonus=min(bonus,0xffffff-streetMoney);
        streetMoney+=bonus;score+=bonus;hiddenCount++;
        static char status[36];
        snprintf(status,sizeof status,"HIDDEN PACKAGE  %d OF 100",hiddenCount);message(status);
    }else{
        int price=priceOf(p.model);
        if(price<0){message("PROPERTY LOCKED");return;}
        if(score<price){message("NOT ENOUGH CASH");return;}
        score-=price;expenses+=price;propertyOwned++;message("PROPERTY PURCHASED");
    }
    collected[i/32]|=1u<<(i%32);checkpoint();
    if(p.kind==-3&&p.model<8){
        constexpr int scenes[]={0,10,0,11,12,0,13,0};
        if(scenes[p.model])bonusScene(scenes[p.model]);
    }
}
static void weapon(int model,int count){
    if(model<259||model>290)return;
    equipped=model-258;
    bullets[equipped]=min(9999,bullets[equipped]+max(1,count));
    message(weapons[equipped].name);
}
static bool shop(unsigned pressed){
    if(driver>=0)return false;
    static int index;
    static char prompt[42];
    for(auto& store:stores){
        if(sq(px-store.x-.5f)+sq(py-store.y-.5f)>25)continue;
        if(index<store.first||index>=store.first+store.n)index=store.first;
        if(pressed&(NextWeapon|PrevWeapon))
            index=store.first+(index-store.first+(pressed&NextWeapon?1:store.n-1))%store.n;
        auto item=goods[index];
        if(pressed&Collect){
            if(score<item.cost)message("NOT ENOUGH CASH");
            else if(item.id?(bullets[item.id]>=(item.id<12?1:9999)):armour>=maxArmour())message("ALREADY FULL");
            else{
                if(item.id)weapon(258+item.id,item.amount);
                else armour=maxArmour();
                score-=item.cost;expenses+=item.cost;fees+=item.cost;
                checkpoint();message("PURCHASED");
            }
            noticeTime=1;
        }else if(noticeTime<=0||(pressed&(NextWeapon|PrevWeapon))){
            snprintf(prompt,sizeof prompt,"Q G  %s  %d USD  Z BUY",item.id?weapons[item.id].name:"ARMOUR",item.cost);
            message(prompt);noticeTime=.25f;
        }
        return true;
    }
    return false;
}
static int rounds,clipWeapon=-1;
static void magazine(){
    clipWeapon=equipped;
    rounds=min(bullets[equipped],weapons[equipped].clip);
    reloadTime=0;
}
static void reload(){
    if(equipped>=16&&bullets[equipped]>rounds&&rounds<weapons[equipped].clip&&!reloadTime){
        reloadTime=equipped==31||equipped==32?1.8f:.9f;
        if(achievements&64)reloadTime*=.5f;
        shotFlash=max(shotFlash,reloadTime);
    }
}
static void switchWeapon(int dir){
    do{equipped=(equipped+dir+33)%33;}while(equipped&&!bullets[equipped]);
    message(weapons[equipped].name);noticeTime=1.2f;
}
static void fireRound(){
    if(Ramp::current>=0){
        if(--rounds<=0)rounds=weapons[equipped].clip;
        return;
    }
    if(clipWeapon!=equipped||rounds<=0)magazine();
    if(--bullets[equipped]<=0)switchWeapon(1);
    else if(--rounds<=0)reload();
}
static float respawn[240];
static void supplies(float dt,unsigned pressed=0){
    for(int i=0;i<pickCount;i++){
        auto& p=pickups[i];
        if(p.kind==-2)continue;
        if(found(i)){
            if(p.kind!=-3||p.model>=8)continue;
            float& till=income[p.model];
            int cap=businessCap(p.model);
            till=min(float(cap),till+dt*(fastClock?15:1)*cap/1440.f);
            if(till<1||driver>=0||fabsf(p.pos.z-foot)>3||sq(p.pos.x-px)+sq(p.pos.y-py)>9)continue;
            if(pressed&Collect){
                int bonus=min(int(till),0xffffff-streetMoney);
                streetMoney+=bonus;score+=bonus;till-=bonus;checkpoint();message("BUSINESS INCOME");
                return;
            }
            if(noticeTime<=0){message("Z  COLLECT INCOME");noticeTime=.6f;}
            continue;
        }
        if(respawn[i]>0){respawn[i]-=dt;continue;}
        if(driver>=0||fabsf(p.pos.z-foot)>3||sq(p.pos.x-px)+sq(p.pos.y-py)>(p.kind<0?9.f:2.25f))continue;
        if(p.kind==-1||p.kind==-3){
            if(pressed&Collect){own(i);return;}
            if(noticeTime<=0){
                static char prompt[36];
                if(p.kind==-1)message("Z  TAKE HIDDEN PACKAGE");
                else{
                    int price=priceOf(p.model);
                    snprintf(prompt,sizeof prompt,"Z  BUY PROPERTY  %d USD",price);
                    message(price<0?"PROPERTY LOCKED":prompt);
                }
                noticeTime=.5f;
            }
            continue;
        }
        if(p.model>=259&&p.model<=290){weapon(p.model,p.ammo);respawn[i]=60;continue;}
        if(p.model==-4&&wanted){wanted--;respawn[i]=60;message("POLICE BRIBE");continue;}
        if(p.model!=366&&p.model!=368)continue;
        int& value=p.model==368?armour:health;
        int limit=p.model==368?maxArmour():maxHealth();
        if(value>=limit)continue;
        value=limit;respawn[i]=60;message(p.model==368?"BODY ARMOUR":"HEALTH");
    }
}
static int escapeStep;
static float hurtTimer,timeLeft;
static Actor place(const Target& t,int model,float angle=0){
    Actor a{};a.x=t.x;a.y=t.y;a.z=t.z;a.angle=angle;a.model=model;a.active=a.parked=true;
    return a;
}
static void setupCast(){
    fill_n(cast,4,Actor{});castCars=0;remaining=0;health=maxHealth();hurtTimer=punch=timeLeft=shotFlash=0;
    reservedCar=stage==LanceCar;
    if(stage==Ken||stage==Ken2||stage==Ken3||stage==Ken4)cast[0]=place(goals[stage],Ped::igken);
    if(stage==Cortez1||stage==Cortez2||stage==Cortez3)cast[0]=place(goals[stage],Ped::igcolon);
    fill_n(strikes,4,0);
    if(stage==Chef){cast[0]=place(goals[Chef],3,3.14f);strikes[0]=3;remaining=1;}
    if(stage==LanceCar){
        for(int i=0;i<3;i++){cast[i]=place(pursuers[i],3);strikes[i]=2;}
        // Reserve a driveable slot for Lance's car until it is collected.
        actors[0]=place(goals[LanceCar],3,3.14f);actors[0].z=9.75f;
    }
    if(stage==JuryA||stage==JuryB){
        castCars=remaining=1;
        cast[0]=place(goals[stage],stage==JuryA?0:2,stage==JuryA?1.66f:1.57f);
        cast[1]=place(jurors[stage-JuryA],stage==JuryA?5:6);
        strikes[0]=4;
    }
    if(stage==Workers){
        remaining=4;goals[Workers]=workers[0];
        for(int i=0;i<4;i++){cast[i]=place(workers[i],7+i%2);strikes[i]=1;}
    }
    if(stage==Vans){
        castCars=remaining=3;goals[Vans]=vans[0];
        for(int i=0;i<3;i++){
            cast[i]=place(vans[i],4,i==2?-1.57f:1.57f);cast[i].z=11;strikes[i]=5;
        }
    }
    if(stage==Gonzalez||stage==Courier||stage==Thief){
        int model=stage==Gonzalez?9:stage==Courier?10:13;
        cast[0]=place(goals[stage],model,3.14f);
        timeLeft=stage==Gonzalez?30:70;
        strikes[0]=stage==Gonzalez?3:2;remaining=1;
        if(stage!=Gonzalez){
            escapeStep=routeStart[stage]+1;
            RouteCursor p;p.move(escapeStep);
            cast[0].x=p.x+.5f;cast[0].y=p.y+.5f;
        }
    }
    if(stage==Mall)cast[0]=place(goals[Mall],10);
    if(stage==Respray){
        for(int i=0;i<2;i++)cast[i]=place({px+i*3-2,py-6,foot},15);
    }
    if(stage==Defend){
        cast[0]=place({463.8f,-496.6f,10},12);
        remaining=3;timeLeft=25;
        for(int i=1;i<=3;i++){
            cast[i]=place({462.f+i*2,-484.f-i*2,10},13,3.14f);
            strikes[i]=2;
        }
    }
    if(stage==Diaz)cast[0]=place(goals[Diaz],12);
}
static void setStage(int value){
    if(!openScm())return;
    score=streetMoney-expenses;progressMade=0;passedName[0]=0;
    strcpy(script.name,"MAIN");
    if(value>=Ken){
        setGlobal(251563,COMMAND_SET_VAR_INT);setGlobal(251570,COMMAND_SET_VAR_INT);
    }else vars[missionFlag/4]=0;
    if(value>=Tailor)for(int i=0;i<9;i++)setGlobal(253675+10*i,COMMAND_SET_VAR_FLOAT);
    for(auto& m:missions){
        if(value>=m.done)completeMission(m);
        else if(value>=m.first){
            setGlobal(m.start,COMMAND_SET_VAR_INT);
            uint32 pc=m.name;expectOp(pc,COMMAND_SCRIPT_NAME);
            for(int i=0;i<8;i++)script.name[i]=S::Read1ByteFromScript(&pc);
            if(!memchr(script.name,0,8))fail("Mission script");
        }
    }
    int kind=value>=Workers&&value<=Cortez1?2:value>=Yacht&&value<=Ken2?1:0;
    if(!endScm()||!outfit(kind))return;
    bool keepLance=passenger.active&&passenger.model==4&&(value==Ammo||value==ReturnHotel);
    if(value==Deal||value==Defend||value==Thief)ammo=30;
    stage=value;
    if(!keepLance){passenger={};aboard=false;}
    if(!keepLance&&(stage==Club||stage==Deal||(stage>=LanceCar&&stage<=ReturnHotel))){
        passenger.active=true;passenger.model=stage==Club?2:4;
        passenger.x=px-1;passenger.y=py;passenger.z=foot;
    }
    setupCast();
    script.at=value==Passed?345075:goals[value].pc;
    script.cmd=value==Passed?COMMAND_REGISTER_MISSION_PASSED:value==Club||value==Ammo?COMMAND_LOCATE_STOPPED_PLAYER_ANY_MEANS_3D:
               value==Hotel||value==Chef?COMMAND_LOCATE_PLAYER_ANY_MEANS_3D:
               value==LanceCar||value==Vans||value==JuryA||value==JuryB?COMMAND_CREATE_CAR:
               value==Workers||value==Hammer?COMMAND_CREATE_CHAR:value==Phone?COMMAND_CREATE_PICKUP:
               value==ReturnHotel?COMMAND_ADD_BLIP_FOR_COORD:COMMAND_LOCATE_PLAYER_ON_FOOT_3D;
    script.playerControl=script.streaming=true;script.ignorePlayer=false;
}
// Two independent records. Never touch the PC saves or any launcher preferences.
static void restartStage(int);
static void retry(int,const char*);
static void checkpoint();
static void briefing(int);
#include "citylife.inc"
#include "chapters.inc"
struct Checkpoint{uint32 magic,serial,value,check;};
struct Inventory{
    uint32 bits[8];uint16 ammo[33];uint8_t weapon,armour;
    uint32 paid,jobs;
    uint16 till[8];
    uint8_t stored[7],reserved;
    uint32 rampages[2],trials;
    CityStats city;
};
static uint32 wonTrials;
static_assert(sizeof(Inventory)==160);
static int inventoryBytes(uint32 magic){return magic==0x34564352?100:magic==0x35564352?132:magic==0x36564352?144:sizeof(Inventory);}
static uint32 saveSerial;
static const char* savePath(int slot){return slot?"adv1.sav":"adv0.sav";}
static uint32 check(const Checkpoint& c){return c.magic^c.serial^(c.value*0x85ebca6bu);}
static uint32 inventoryCheck(const Checkpoint& c,const Inventory& inv){
    uint32 sum=check(c);
    for(int i=0;i<inventoryBytes(c.magic);i++)sum=(sum^reinterpret_cast<const uint8_t*>(&inv)[i])*16777619u;
    return sum;
}
static int resumeStage(){
    int value=Hotel;saveSerial=0;streetMoney=0;
    Inventory selected{};
    for(int slot=0;slot<2;slot++){
        FILE* fp=openData(savePath(slot));if(!fp)continue;
        Checkpoint c{};
        Inventory inv{};
        bool ok=fread(&c,1,sizeof c,fp)==sizeof c;
        if(c.magic==0x34564352||c.magic==0x35564352||c.magic==0x36564352||c.magic==0x37564352)ok=ok&&fread(&inv,inventoryBytes(c.magic),1,fp)==1&&
            c.check==inventoryCheck(c,inv)&&(c.value&255)<=unsigned(Chapters::finish)&&inv.weapon<33&&inv.armour<=(inv.reserved&32?150:100)&&inv.paid<=0x1100000;
        else ok=ok&&c.check==check(c)&&
            ((c.magic==0x31564352&&c.value<=Passed)||(c.magic==0x32564352&&(c.value&255)<=Passed)||
             (c.magic==0x33564352&&(c.value&255)<=unsigned(Chapters::finish)));
        fclose(fp);
        if(ok&&c.serial>saveSerial){saveSerial=c.serial;value=c.value&255;streetMoney=c.value>>8;selected=inv;}
    }
    memcpy(collected,selected.bits,sizeof collected);
    hiddenCount=propertyOwned=0;
    expenses=fees=selected.paid;completedJobs=selected.jobs;achievements=selected.reserved;
    stats=selected.city;
    stats.imports&=0xffffff;stats.shops&=4095;stats.jumps[1]&=15;
    for(int i=0;i<8;i++)income[i]=min(int(selected.till[i]),businessCap(i));
    memcpy(parkedAt,selected.stored,sizeof parkedAt);
    memcpy(Ramp::done,selected.rampages,sizeof Ramp::done);
    wonTrials=selected.trials&0x3fff;
    taxiFares=min(100,int((selected.trials>>16)&127));
    medicDone=selected.trials&(1u<<23);iceDone=selected.trials&(1u<<24);
    for(int i=0;i<pickCount;i++)if(found(i)){
        auto& p=pickups[i];
        if(p.kind==-1)hiddenCount++;
        if(p.kind==-3){expenses+=max(0,properties[p.model].price);propertyOwned++;}
    }
    equipped=selected.weapon;armour=selected.armour;
    for(int i=0;i<33;i++)bullets[i]=min(9999,int(selected.ammo[i]));
    magazine();
    return value;
}
static void checkpoint(){
#if (defined(ESP_PLATFORM) && !defined(VC_PROBE)) || defined(TEST_SAVE)
    Checkpoint c{0x37564352u,saveSerial+1,uint32(stage)|(uint32(streetMoney)<<8),0};
    Inventory inv{};
    memcpy(inv.bits,collected,sizeof collected);inv.weapon=Ramp::current>=0?Ramp::previous:equipped;inv.armour=armour;
    memcpy(inv.rampages,Ramp::done,sizeof Ramp::done);
    // Older saves have zeroes above trial 13; retain the 160-byte layout.
    inv.trials=wonTrials|(uint32(taxiFares)<<16)|(uint32(medicDone)<<23)|(uint32(iceDone)<<24);
    inv.city=stats;
    for(int i=0;i<33;i++)inv.ammo[i]=bullets[i];
    inv.paid=fees;inv.jobs=completedJobs;inv.reserved=achievements;
    for(int i=0;i<8;i++)inv.till[i]=uint16(income[i]);
    memcpy(inv.stored,parkedAt,sizeof parkedAt);
    c.check=inventoryCheck(c,inv);
    FILE* fp=openData(savePath(c.serial&1),"wb");
    if(!fp){saveWarning=true;return;}
    bool ok=fwrite(&c,1,sizeof c,fp)==sizeof c&&fwrite(&inv,1,sizeof inv,fp)==sizeof inv;
    saveWarning=fclose(fp)!=0||!ok;
    if(!saveWarning)saveSerial=c.serial;
#endif
}
#include "garages.inc"
#include "jobs.inc"
#include "activities.inc"
#include "rooms.inc"
static void dot(int,int,int,uint16);
#include "ordnance.inc"
namespace Ramp{
static void stop(){
    if(current<0)return;
    current=-1;equipped=previous;magazine();
    for(int k=cars;k<int(ARRAY_SIZE(actors));k++)if(actors[k].model==13)actors[k].active=false;
}
static bool update(unsigned pressed,float dt){
    if(current<0){
        if(Work::job||!Work::available())return false;
        for(int i=0;i<35;i++){
            auto& r=rampages[i];
            if(passed(i)||sq(px-r.x)+sq(py-r.y)>25)continue;
            if(!(pressed&Job)){
                if(noticeTime<=0){message("Y  RAMPAGE");noticeTime=.6f;}
                return false;
            }
            current=i;previous=equipped;left=r.goal;seconds=120;
            equipped=r.weapon;rounds=weapons[equipped].clip;clipWeapon=equipped;reloadTime=0;
            message("RAMPAGE");return true;
        }
        return false;
    }
    if(left<=0){
        done[current/32]|=1u<<(current%32);
        int reward=min(0xffffff-streetMoney,count()==35?1000:count()*50);
        streetMoney+=reward;score+=reward;stop();checkpoint();message("RAMPAGE PASSED");return true;
    }
    if((pressed&Job)||(seconds-=dt)<=0){stop();message("RAMPAGE FAILED");return true;}
    equipped=rampages[current].weapon;
    // Keep a small group of mission opponents in reach on the one-layer map.
    for(int k=0;k<4;k++){
        auto& a=actors[is(3)?k+1:cars+k];
        if(is(3)&&(k+1==driver||k+1==patrol))continue;
        if(a.active&&!a.wreck&&(a.down>0||((is(3)||a.model==13)&&distance2(a,px,py)<28*28)))continue;
        float angle=yaw+(k-1.5f)*.48f;
        float x=px+14*sinf(angle),y=py+14*cosf(angle);
        int h=elevation(x,y);
        if(h!=noFloor&&fabsf(foot-h/32.f)<2)a=place({x,y,h/32.f},is(3)?k:13,angle+3.14f);
    }
    return true;
}
}
static void restartStage(int value){
    Ordnance::reset();
    Work::job=Work::None;
    holdTime=0;
    Ramp::stop();
    magazine();
    pageIndex=-1;noticeTime=0;
    clearWanted();patrol=-1;policeTimer=arrestTime=0;Life::horn=false;
    passenger={};aboard=useHeld=false;
    taxiLift=0;
    resetPosition(value==Hotel);if(!ready)return;
    if(value>Hotel){
        auto t=value==Vans?workers[0]:value==Cortez1?vans[2]:goals[min(value,int(Passed))-1];
        if(value>=Passed&&Chapters::finish>Passed){
            if(!Chapters::read(value))return;
            t=value==Chapters::finish?Chapters::goal:Target{Chapters::r.sx+.5f,Chapters::r.sy+.5f};
        }
        px=t.x;py=t.y;
        // The PC checkpoint is inside the lobby. A resumed street session
        // needs a few metres of pavement for the approach and the camera.
        if(value==Ken){px=235;py=-1277.5f;yaw=-1.57079633f;}
        if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor){storyFail("Checkpoint cell");return;}
        foot=elevation(px,py)/32.f;
        fill_n(actors,ARRAY_SIZE(actors),Actor{});populate(true);
    }
    setStage(min(value,int(Passed)));
    if(ready&&value>=Passed&&Chapters::finish>Passed)Chapters::setup(value,true);
    if(value==Ammo&&ready){
        actors[0]=place(goals[LanceCar],3,3.14f);actors[0].z=foot;
    }
}
static void retry(int value,const char* why){
    restartStage(value);
    if(ready){checkpoint();message(why);}
}
static void recoverPlayer(bool busted){
    // Service interruption in free roam: keep the current story checkpoint.
    if(!Work::available()){retry(stage,busted?"BUSTED  RETRY":"WASTED  RETRY");return;}
    constexpr int fine[]={100,100,200,400,600,900,1500};
    int amount=clamp(busted?fine[clamp(wanted,0,6)]:100,0,max(score,0));
    int nearest=0;
    float best=1e10f;
    for(int k=0;k<numRestarts[busted];k++){
        auto p=restarts[busted][k].pos;
        float delta=sq(p[0]-px)+sq(p[1]-py);
        if(delta<best){best=delta;nearest=k;}
    }
    expenses+=amount;fees+=amount;
    Ramp::stop();equipped=armour=0;fill_n(bullets,33,0);
    restartStage(stage);
    auto& r=restarts[busted][nearest];
    if(ready&&numRestarts[busted]&&loadCell(cellFor(r.pos[0],r.pos[1]))){
        int h=elevation(r.pos[0],r.pos[1]);
        if(h!=noFloor){
            px=r.pos[0];py=r.pos[1];foot=h/32.f;yaw=-r.heading*.017453293f;
            fill_n(actors,ARRAY_SIZE(actors),Actor{});populate(true);
        }else loadCell(cellFor(px,py));
    }
    script.hour=(script.hour+6)%24;
    static char line[36];
    snprintf(line,sizeof line,"%s  %d USD",busted?"BUSTED":"WASTED",amount);
    checkpoint();message(line);
}
static bool cortezAction(unsigned keys,float dt){
    bool defend=stage==Defend;
    if((timeLeft-=dt)<=0){
        if(stage==Gonzalez)retry(Cortez1,"GONZALEZ ESCAPED");
        else if(stage==Courier)retry(Cortez2,"COURIER ESCAPED");
        else retry(Cortez3,defend?"DIAZ KILLED":"CASH LOST");
        return false;
    }
    int k=-1;float best=1e6f;
    if(stage==Courier||stage==Thief){
        auto& a=cast[0];
        if(escapeStep<routeStart[stage+1]){
            RouteCursor p;
            for(int j=routeStart[stage];j<=escapeStep;j++)p.move(j);
            float dx=p.x+.5f-a.x,dy=p.y+.5f-a.y;
            float d=sqrtf(dx*dx+dy*dy),step=min(d,dt*3.1f);
            if(d>.001f){
                a.angle=atan2f(dx,dy);Life::move(a,Life::Run,step);
                a.x+=dx*step/d;a.y+=dy*step/d;
                int h=elevation(a.x,a.y);if(h!=noFloor)a.z=h/32.f;
            }
            if(d<=step+.001f)escapeStep++;
        }
        goals[stage].x=a.x;goals[stage].y=a.y;goals[stage].z=a.z;
    }
    for(int i=defend?1:0;i<(defend?4:1);i++){
        auto& a=cast[i];if(!a.active)continue;
        if(defend){
            float dx=cast[0].x-a.x,dy=cast[0].y-a.y;
            a.angle=atan2f(dx,dy);
            if(dx*dx+dy*dy>3){a.x+=dt*sinf(a.angle);a.y+=dt*cosf(a.angle);Life::move(a,Life::Walk,dt);}
            else if(!a.action)Life::play(a,Life::Aim);
        }
        float d=distance2(a,px,py);
        if(d<best){best=d;k=i;}
    }
    bool gun=defend||stage==Thief;
    if(k<0||driver>=0)return false;
    if(defend){goals[Defend].x=cast[k].x;goals[Defend].y=cast[k].y;}
    if(!(keys&Action)||punch>0||shotFlash>0||best>(gun?32*32:5))return false;
    auto& a=cast[k];
    if(best>.01f)yaw=atan2f(a.x-px,a.y-py)-(gun?.16f:.42f);
    if(gun){
        Life::alarm(px,py,foot,Life::Gun);
        if(!ammo){retry(Cortez3,"OUT OF AMMO");return false;}
        --ammo;shotFlash=.32f;effect(74);
    }else{punch=.5f;effect(173);}
    if(--strikes[k]==0){collapse(a);a.active=false;remaining--;}
    else Life::play(a,Life::Hit,.5f);
    if(!remaining&&(stage==Courier||stage==Thief)){
        // A drop must remain reachable even if a simplified path cut a corner.
        if(elevation(a.x,a.y)!=noFloor)goals[stage+1]=goals[stage];
        else goals[stage]=goals[stage+1];
    }
    return remaining==0;
}
static bool fight(unsigned keys,float dt){
    bool pursuit=stage==LanceCar;
    bool jury=stage==JuryA||stage==JuryB;
    int count=pursuit?3:stage==Workers?4:stage==Vans?3:1;
    if(jury&&driver>=0&&fabsf(speed)>3&&distance2(cast[1],px,py)<4){
        retry(Ken3,"JUROR KILLED  RETRY AT KEN");return false;
    }
    float best=1e9f;
    int target=-1;
    hurtTimer-=dt;
    for(int i=0;i<count;i++){
        auto& a=cast[i];
        if(!a.active)continue;
        float d=distance2(a,px,py);
        if(pursuit||stage==Chef){
            a.angle=atan2f(px-a.x,py-a.y);
            if(pursuit&&d>1.6f&&d<1600){
                float step=min(dt*2.7f,sqrtf(d)-1.2f);
                a.x+=step*sinf(a.angle);a.y+=step*cosf(a.angle);
                Life::move(a,Life::Run,step);
                int h=elevation(a.x,a.y);if(h!=noFloor)a.z=h/32.f;
            }
            if(driver<0&&d<2.6f&&hurtTimer<=0){
                Life::play(a,Life::Swing,.68f);
                int absorbed=min(10,armour);armour-=absorbed;health-=10-absorbed;hurtTimer=1.f;
                hurt(Ken2);
            }
        }
        if(d<best){best=d;target=i;}
    }
    if(health<=0)return false;
    if(target<0)return false;
    if(stage==Workers||stage==Vans)goals[stage]=stage==Workers?workers[target]:vans[target];
    if(driver>=0||!(keys&Action)||punch>0)return false;
    auto& a=cast[target];
    if(best>(castCars?10.f:4.84f)||fabsf(a.z-foot)>2)return false;
    punch=.5f;
    effect(castCars?174:168);
    if(best>.01f)yaw=atan2f(a.x-px,a.y-py)-.42f;
    if(--strikes[target]){if(!castCars)Life::play(a,Life::Hit,.5f);return false;}
    if(!castCars)collapse(a);
    a.active=false;
    if(pursuit)return false;
    if(--remaining==0)return true;
    message(stage==Workers?"RIOT  FIND THE NEXT WORKER":"VAN DESTROYED");
    return false;
}
static void civilians(unsigned keys,float dt){
    for(auto& d:drops)if(d.ttl>0){
        d.ttl-=dt;
        if(d.ttl>0&&d.ttl<29.55f&&fabsf(foot-d.z)<1.5f&&sq(d.x-px)+sq(d.y-py)<2.25f){
            int amount=min(d.amount,0xffffff-streetMoney);
            streetMoney+=amount;score+=amount;d.ttl=0;
            static char cash[24];snprintf(cash,sizeof cash,"PICKED UP  %d USD",amount);
            if(noticeTime<=0){message(cash);noticeTime=1.3f;}
        }
    }
    if(!(keys&(Action|Kick))||punch>0||shotFlash>0||(driver>=0&&!(keys&Action)))return;
    kicking=(keys&Kick)&&driver<0;
    if(kicking&&Ramp::current>=0)return;
    bool cannon=driver>=0&&(rideId(actors[driver].model)==0||rideId(actors[driver].model)==87);
    if(driver>=0&&!cannon&&!(equipped>=23&&equipped<=26))return;
    if(Ramp::current<0){
        if(stage==155||stage==191||stage==192||stage==205)return;
        if(stage==Defend||stage==Thief)return;
        for(auto& a:cast)if(a.active&&distance2(a,px,py)<11)return;
        if(stage<Passed&&sq(goals[stage].x-px)+sq(goals[stage].y-py)<9)return;
        if(stage>=Passed&&stage<Chapters::finish&&(Chapters::fightMode||sq(Chapters::goal.x-px)+sq(Chapters::goal.y-py)<16))return;
    }
    Actor* target=nullptr;
    int arm=kicking?0:cannon?29:equipped;
    auto& w=weapons[arm];
    bool gun=arm>=12;
    float best=sq(kicking?2.65f:w.range);
    for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
        auto& a=actors[i];
        if(!a.active||a.down>0||fabsf(a.z-foot)>1.5f||Ramp::is(3)||(Ramp::current>=0&&a.model!=13))continue;
        float distance=distance2(a,px,py);
        float toward=(a.x-px)*sinf(yaw)+(a.y-py)*cosf(yaw);
        if(toward<0||(gun&&toward*toward<distance*(zoom?.997f:.87f)))continue;
        if(distance<best){best=distance;target=&a;}
    }
    int vehicle=-1;
    if((!target||cannon)&&(Ramp::current<0||Ramp::is(3)))for(int i=0;i<cars;i++){
        auto& a=actors[i];
        if(i==driver||!a.active||a.wreck||a.hits>=1000||(i==0&&reservedCar))continue;
        float distance=distance2(a,px,py);
        float toward=(a.x-px)*sinf(yaw)+(a.y-py)*cosf(yaw);
        if(toward>0&&toward*toward>distance*(zoom?.99f:.86f)&&distance<best){
            best=distance;target=&a;vehicle=i;
        }
    }
    if(!gun&&arm<=1&&!kicking){
        body.combo=body.fight>0?(body.combo+1)%3:0;
        body.fight=1.45f;
    }
    if(!target&&!gun){punch=.5f;return;}
    if(Ordnance::special(arm)&&Ordnance::shot.arm)return;
    gunSound(arm);
    if(gun){
        Life::alarm(px,py,foot,Life::Gun);
        shotFlash=cannon?.7f:arm<16?.5f:max(.1f,w.delay*.001f);
        if(!cannon)fireRound();
    }else punch=.5f;
    if(Ordnance::special(arm)){Ordnance::launch(arm,target);return;}
    if(!target)return;
    auto& a=*target;
    float dir=atan2f(a.x-px,a.y-py);
    if(driver<0)yaw=dir-(zoom?0.f:gun?.12f:.32f);
    if(vehicle>=0){
        a.hits+=arm==29||arm==12?1000:w.damage*3;
        if(Ramp::is(3)&&a.hits>=1000)Ramp::left--;
        else if(a.hits>=1000)a.weaponKill=true;
        return;
    }
    a.angle=dir+3.14159f;
    if(!gun)Life::alarm(a.x,a.y,a.z,Life::Fight,&a);
    auto& p=Life::statsFor(a.model);
    int amount=kicking?16:w.damage;
    if(!gun&&Ramp::current<0)amount=(p.flags&32)?24:max(1,(amount*p.weakness+16)/32);
    a.hits+=amount;
    if(a.hits>=24){
        knockDown(a,dir,kicking?4.7f:2.4f,true);
        if(a.model==13&&((Ramp::is(0)&&driver<0)||(Ramp::is(1)&&driver>=0)))Ramp::left--;
        else streetKill(a.model==15);
    }
    else{Life::struck(a,gun);a.step=0;}
}
static void storyTick(unsigned keys,float dt){
    unsigned pressed=keys&~held;held=keys;
    zoom=0;
    if(body.death){
        dt=clamp(dt,0.f,.2f);
        body.death+=dt;
        updateActors(dt*.35f);
        if(body.death>=2.4f){
            if(body.retryAt>=0)retry(body.retryAt,"WASTED  RETRY");
            else recoverPlayer(false);
        }
        return;
    }
    if(pageIndex>=0){
        if(pressed&Hand)pageIndex=-1;
        else if(pressed&Start){if(++pageIndex>=pageEnd)endDialogue();else showPage();}
        return;
    }
    if(pressed&Reset){restartStage(stage);return;}
    if(pressed&SaveGame){checkpoint();if(!saveWarning)message("CHECKPOINT SAVED");return;}
    if(Room::id>=0||(pressed&DoorKey)){Room::update(keys,pressed,clamp(dt,0.f,.2f));return;}
    if((pressed&CameraKey)&&driver>=0)carCamera=(carCamera+1)%3;
    if((pressed&Horn)&&driver>=0&&rideId(actors[driver].model)==10)siren=!siren;
    if(Ramp::current>=0)pressed&=~(Collect|NextWeapon|PrevWeapon|Start|Reload);
    else if(shop(pressed))pressed&=~Collect;
    else if(Work::job!=Work::Trial&&(pressed&(NextWeapon|PrevWeapon)))switchWeapon(pressed&NextWeapon?1:-1);
    if(keys&Reset)return;
    advanceClock(dt,pressed&TimeKey);
    noticeTime-=dt;
    punch=max(0.f,punch-dt);
    if(!punch)kicking=false;
    crouched=(keys&Duck)&&driver<0&&!jumpHeight;
    shotFlash=max(0.f,shotFlash-dt);
    if(clipWeapon!=equipped||(reloadTime>0&&(reloadTime-=max(0.f,dt))<=0))magazine();
    if(pressed&Reload)reload();
    if((keys&AimKey)&&driver<0&&!(keys&Use)){
        if(stage==191||stage==192)zoom=2;
        else if(equipped>=16)zoom=equipped==27||equipped==28?4:2;
    }
    if((pressed&Jump)&&driver<0&&jumpHeight==0&&body.land<.15f)jumpSpeed=highJump?10.f:4.7f;
    int wasDriving=driver;
    for(int i=castCars;i<int(ARRAY_SIZE(cast));i++)if(cast[i].active)Life::tick(cast[i],clamp(dt,0.f,.2f));
    float previousX=px;
    walk(keys,dt);
    if(ready&&Room::approach(previousX)){
        if(stage==Hotel){setStage(Ken);if(ready)dialogue(1);}
        return;
    }
    if(wasDriving<0&&driver>=0){
        int id=rideId(actors[driver].model);
        if(id==24)health=min(maxHealth(),health+20);
        if(id==31)armour=maxArmour();
        if(id==10&&!bullets[19]){weapon(277,5);magazine();}
    }
    bool busy=ready&&activities(keys,pressed,clamp(dt,0.f,.2f));
    if(ready)civilians(busy||Work::job||(stage>=Passed&&Chapters::airborne)?keys&~(Action|Kick):keys,clamp(dt,0.f,.2f));
    if(ready&&!Ordnance::update(clamp(dt,0.f,.2f)))return;
    if(ready&&!streetLife(clamp(dt,0.f,.2f)))return;
    if(ready&&arrestTime>=2){recoverPlayer(true);return;}
    if(busy||Stunt::id>=0)return;
    if(ready&&Ramp::update(pressed,clamp(dt,0.f,.2f)))return;
    if(ready)supplies(clamp(dt,0.f,1.f),pressed);
    if(!ready)return;
    if(!Work::job&&garageAction(pressed))return;
    if(Work::update(keys,pressed,clamp(dt,0.f,.2f)))return;
    if(passenger.active&&passenger.model==1&&(driver<0||!pickupGirl)){passenger={};aboard=false;}
    if(stage>=Passed){Chapters::tick(keys,pressed,clamp(dt,0.f,.2f));return;}
    if(passenger.active&&distance2(passenger,px,py)>900){
        if(stage==Club)retry(Ken,"MERCEDES LOST  RETRY AT KEN");
        else if(stage==Deal)retry(Cortez3,"LANCE LOST  RETRY AT CORTEZ");
        else retry(Ken2,"LANCE LOST  RETRY AT KEN");
        return;
    }
    if(stage==Gonzalez||stage==Courier||stage==Defend||stage==Thief){
        if(!cortezAction(keys,clamp(dt,0.f,.2f)))return;
    }else if(stage==Chef||stage==JuryA||stage==JuryB||stage==Workers||stage==Vans){
        if(!fight(keys,clamp(dt,0.f,.2f)))return;
    }else{
        if(stage==LanceCar){
            fight(keys,clamp(dt,0.f,.2f));if(stage!=LanceCar)return;
        }
        auto& t=goals[stage];
        if(fabsf(t.x-px)>t.rx||fabsf(t.y-py)>t.ry||fabsf(t.z-foot)>t.rz)return;
        if(stage==LanceCar){
            if(driver!=0||!aboard){message("F ENTER INFERNUS  WAIT FOR LANCE");return;}
        }else if(stage==Respray){
            if(driver<0){message("ENTER A CAR AND DRIVE INSIDE");return;}
            if(fabsf(speed)>1)return;
            actors[driver].hits=0;clearWanted();
        }else if(stage==Club||stage==Ammo||stage==ReturnHotel||stage==Deal){
            if(fabsf(speed)>.15f||motion||distance2(passenger,px,py)>16){
                message(stage==Club?"STOP WITH MERCEDES":"STOP WITH LANCE");return;
            }
        }else if(driver>=0){message("LEAVE CAR WITH F");return;}
        if((stage==Phone||stage==Hammer||stage==Chips||stage==Case||stage==Rifle)&&!(pressed&Action))return;
        if(stage==Cortez3&&!(pressed&Start)){message("ENTER  GUARDIAN ANGELS");return;}
    }
    int old=stage;
    setStage(stage+1);if(!ready)return;
    if(old==Hotel)dialogue(1);
    if(old==Ken)dialogue(2);
    if(old==Tailor)message("SOIREE SUIT  GO TO THE YACHT");
    if(old==Yacht)dialogue(3);
    if(old==Club)message("MISSION PASSED  100 DOLLARS");
    if(old==Ken2)dialogue(4);
    if(old==Malibu)dialogue(5);
    if(old==Chef)message("CHEF DOWN  E TAKE PHONE");
    if(old==Phone)dialogue(6);
    if(old==LanceCar)message("DRIVE TO AMMU NATION WITH LANCE");
    if(old==Ammo)message("RETURN TO OCEAN VIEW WITH LANCE");
    if(old==ReturnHotel)message("MISSION PASSED  200 DOLLARS");
    if(old==Ken3)dialogue(7);
    if(old==Hammer)message("HAMMER  DAMAGE THE CAR  SPARE JURORS");
    if(old==JuryA)message("FIRST JUROR SCARED");
    if(old==JuryB)message("MISSION PASSED  400 DOLLARS");
    if(old==Ken4)dialogue(8);
    if(old==Overalls)message("START A FIGHT WITH FOUR WORKERS");
    if(old==Workers)message("RIOT  DESTROY THREE VANS");
    if(old==Vans)message("MISSION PASSED  1000 DOLLARS");
    if(old==Cortez1)dialogue(9);
    if(old==Penthouse)message("STOP GONZALEZ BEFORE HE ESCAPES");
    if(old==Gonzalez)message("WANTED  GET A CAR AND RESPRAY");
    if(old==Respray)message("MISSION PASSED  250 DOLLARS");
    if(old==Cortez2)dialogue(10);
    if(old==Mall)dialogue(11);
    if(old==Courier)message("TAKE THE CHIPS");
    if(old==Deliver)message("500 DOLLARS  ENTER AT CORTEZ");
    if(old==Cortez3)dialogue(12);
    if(old==Rifle)message("GO TO THE DEAL WITH LANCE");
    if(old==Lookout)message("HOLD E TO PROTECT DIAZ");
    if(old==Defend)message("STOP THE THIEF  TAKE THE MONEY");
    if(old==Diaz)message("MISSION PASSED  1000 DOLLARS");
    if(stage==Passed&&Chapters::finish>Passed&&Chapters::read(stage))Chapters::setup(stage,false);
    if(ready)checkpoint();
}
static void dot(int x,int y,int r,uint16 col){
    for(int j=max(0,y-r);j<=min(134,y+r);j++)
        for(int i=max(0,x-r);i<=min(239,x+r);i++)screen[j][i]=col;
}
static void overview(bool extras=false){
    memset(screen,0,sizeof screen);
    auto fp=openData("map.bin");
    bool ok=fp!=nullptr;
    for(int y=0;y<135&&ok;y++)ok=fread(screen[y]+52,2,135,fp)==135;
    if(fp)fclose(fp);
    if(!ok){text(50,"MAP SD ERROR",0xffff,72);return;}
    auto mark=[](float x,float y,int r,uint16 color){
        dot(52+int((x+2000)*.03375f),int((2000-y)*.03375f),r,color);
    };
    if(extras){
        for(int i=0;i<36;i++)if(!jumped(i))mark(stuntJumps[i].x,stuntJumps[i].y,1,0xe0ff);
        for(auto p:foodStops)mark(p.x,p.y,1,0xff07);
        for(int i=0;i<12;i++)if(!(stats.shops&(1u<<i)))mark(shopkeepers[i].x,shopkeepers[i].y,1,0x1f00);
        mark(importBay.x,importBay.y,1,0x4707);
        for(auto& d:doors)mark(d.x,d.y,1,0x1ff8);
        for(int i=0;i<2;i++)for(int j=0;j<numRestarts[i];j++){
            auto p=restarts[i][j].pos;mark(p[0],p[1],1,i?0x00fc:0x3ff8);
        }
        mark(px,py,2,0);mark(px,py,1,0xffff);
        text(12,"YOU",0xffff,4);text(29,"JUMP",0xe0ff,4);text(46,"FOOD",0xff07,4);
        text(63,"STORE",0x1f00,4);text(80,"IMPORT",0x4707,4);
        text(97,"DOOR I",0x1ff8,4);
        text(12,"HOSPITAL",0x3ff8,190);text(29,"POLICE",0x00fc,190);
        text(110,"G BACK",0xffff,192);
        return;
    }
    if(Work::job){
        mark(Work::destination.x,Work::destination.y,2,0x3ff8);
    }else if(stage>=Passed&&stage<Chapters::finish){
        for(int i=0;i<Chapters::r.count;i++)mark(Chapters::r.dots[i][0],Chapters::r.dots[i][1],0,0x3ff8);
        mark(Chapters::goal.x,Chapters::goal.y,2,0x3ff8);
    }else if(stage<Passed){
        RouteCursor p;
        for(int i=routeStart[stage];i<routeStart[stage+1];i++){p.move(i);mark(p.x,p.y,0,0x3ff8);}
        mark(goals[stage].x,goals[stage].y,2,0);
        mark(goals[stage].x,goals[stage].y,1,0x3ff8);
    }
    for(auto& s:stores)mark(s.x,s.y,1,0x1ff8);
    for(int i=0;i<35;i++)if(!Ramp::passed(i))mark(rampages[i].x,rampages[i].y,0,0x1f00);
    for(int i=0;i<garageCount;i++)if(garages[i].kind==5){
        auto p=garages[i].coords;mark((p[3]+p[5])*.5f,(p[4]+p[6])*.5f,1,0xff07);
    }
    for(int i=0;i<pickCount;i++)if(pickups[i].kind==-3){
        auto& p=pickups[i];mark(p.pos.x,p.pos.y,1,found(i)?0x00fc:0x4707);
    }
    mark(px,py,2,0);mark(px,py,1,0xffff);
    text(97,"WEAPONS",0x1ff8,4);
    text(114,"RAMPAGE",0x1f00,4);
    text(12,"YOU",0xffff,4);text(29,"GOAL",0x3ff8,4);
    text(46,"SPRAY",0xff07,4);text(63,"BUY",0x4707,4);text(80,"OWNED",0x00fc,4);
    text(110,"ESC BACK",0xffff,190);
    text(90,"G MORE",0xffff,190);
}
#include "dialogue.inc"
#include "frontend.inc"
#include "navigation.inc"
static void guide(){
    char line[40];
    if(Room::id>=0){
        using namespace Room;
        shadowText(5,5,doors[id].title,pink);
        if(seconds>0){
            snprintf(line,sizeof line,"%d SEC  %d PTS  %d LEFT",int(ceilf(seconds)),points,shots);
            shadowText(5,16,line);
            for(int i=0;i<3;i++){
                int u=aim(i),v=42+i*12;
                dot(u,v,6,0);dot(u,v,5,0xffff);dot(u,v,3,pink);dot(u,v,1,0);
            }
            for(int i=0;i<3;i++)dot(int(cursor),42+i*12,1,shotFlash>.15f?0xe0ff:cyan);
            shadowText(5,121,"A D AIM   E SHOOT   45 POINTS",cyan);
        }else{
            if(tipsOn)shadowText(5,16,"I EXIT   WASD MOVE");
            if(noticeTime>0||saveWarning)shadowText(5,121,saveWarning?"SAVE FAILED":notice,pink);
            else if(tipsOn)shadowText(5,121,hint(),cyan);
        }
        return;
    }
    if(pedInfo){
        int live=0,down=0;
        for(int i=cars;i<int(ARRAY_SIZE(actors));i++)if(actors[i].active){live++;down+=actors[i].down>0;}
        snprintf(line,sizeof line,"PEDS %d  DOWN %d",live,down);shadowText(5,37,line,cyan);
    }
    Ordnance::draw();
    for(auto& p:drops)if(p.ttl>0){
        float dx=p.x-px,dy=p.y-py,z=chaseBack()+dx*sinf(viewYaw())+dy*cosf(viewYaw());
        if(radarOn&&dx*dx+dy*dy<52*52)dot(21+roundf(dx/4),114-roundf(dy/4),1,mint);
        if(z<2||z>32)continue;
        int x=int(117+157.5f*max(1,zoom)*(dx*cosf(viewYaw())-dy*sinf(viewYaw()))/z);
        int y=int(51+157.5f*max(1,zoom)*(foot+chaseHeight()-p.z-.52f)/z);
        if(x>0&&x<234&&y>0&&y<126)digits(x,y,"$",mint);
    }
    if(Stunt::id>=0){
        snprintf(line,sizeof line,"UNIQUE STUNT  %d OF 36",jumpCount());
    }else if(Ramp::current>=0){
        const char* mode=Ramp::is(1)?"DRIVE BY":Ramp::is(2)?"RUN OVER":Ramp::is(3)?"CARS":"GANG";
        snprintf(line,sizeof line,"%s %d   %d SEC",mode,Ramp::left,int(Ramp::seconds));
    }else if(stage<Chapters::finish||Work::job){
        auto& t=Work::job?Work::destination:stage<Passed?goals[stage]:Chapters::goal;
        float dx=t.x-px,dy=t.y-py,d=sqrtf(dx*dx+dy*dy);
        snprintf(line,sizeof line,"%s  %d M",Work::job?Work::title():stage<Passed?objectives[stage]:Chapters::course?"BUOY":Chapters::airborne?Chapters::airHint():stage==54||stage==121?"F BOARD":Chapters::taskHint(),int(d));
        if(radarOn)GPS::draw(t,d);
        float scale=min(.25f,13/max(.01f,d));
        int x=21+int(roundf(dx*scale)),y=114-int(roundf(dy*scale));
        if(radarOn){
            if(Work::job)dot(x,y,2,mint);
            else if(stage==Ken||stage==Ken2||stage==Ken3||stage==Ken4)icon(x-4,y-4,8,8,radar_lawyer,radar_lawyerColors);
            else if(stage==Cortez1||stage==Cortez2||stage==Cortez3)icon(x-4,y-4,8,8,radar_cortez,radar_cortezColors);
            else if(stage==Hotel||stage==ReturnHotel)icon(x-4,y-4,8,8,radar_save,radar_saveColors);
            else{dot(x,y,2,0);dot(x,y,1,pink);}
        }
        float back=chaseBack(),z=back+dx*sinf(viewYaw())+dy*cosf(viewYaw());
        if(z>1&&d<45){
            x=int(120+157.5f*max(1,zoom)*(dx*cosf(viewYaw())-dy*sinf(viewYaw()))/z);
            y=int(51+157.5f*max(1,zoom)*(foot+chaseHeight()-t.z-1)/z);
            for(int j=0;j<6;j++)for(int k=j-5;k<=5-j;k++)dot(x+k,y+j,0,0x3ff8);
            if(Work::job==Work::Fire)for(int j=0;j<22;j++)
                dot(x+j%5-2,y+5+j%13-int(signalClock*10+j)%5,1,j&1?0x00fc:0xe0ff);
        }
    }else snprintf(line,sizeof line,"FREE ROAM  %d USD",score);
    if(tipsOn){
        shadowText(5,5,line,pink);
        if(Work::job){
            if(Work::job==Work::Trial&&Work::level==1)snprintf(line,sizeof line,Work::phase<6?"Q G  SELECT RACE":"GO TO START");
            else if(Work::job==Work::Chopper||Work::job==Work::Trial)
                snprintf(line,sizeof line,"%d OF %d   %d SEC",Work::level,Work::job==Work::Trial?Work::gates:heliStart[Work::phase+1]-heliStart[Work::phase],int(Work::seconds));
            else snprintf(line,sizeof line,"LEVEL %d  %d SEC",Work::level,int(Work::seconds));
            shadowText(5,16,line);
        }else if(driver>=0&&Stunt::id<0&&nearRamp()>=0&&rideKind(actors[driver].model)<2)
            shadowText(5,16,speed<4?"SPEED UP FOR JUMP":"J  STUNT JUMP",cyan);
        else if(driver<0&&Room::nearest()>=0)shadowText(5,16,
            Room::lobby?"WALK IN  OR  I  ENTER":"I  ENTER BUILDING",cyan);
        if(stage==Club)shadowText(5,16,aboard?"ABOARD":"WAIT MERC");
        if(stage==Ammo||stage==ReturnHotel||stage==Deal)shadowText(5,16,aboard?"ABOARD":"WAIT LANCE");
    }
    if(shotFlash>.19f&&!zoom){dot(139,58,2,0xffff);dot(139,58,1,0xe0ff);}
    if(arrestTime>.1f)shadowText(5,39,"MOVE  ARREST",pink);
    if(stage>=117&&stage<=119){
        snprintf(line,sizeof line,"BOMB  %d  KEEP SPEED",int(ceilf(Chapters::fuse)));
        shadowText(5,27,line,Chapters::fuse<6?pink:cyan);
    }
    if(stage==239||stage==241){
        snprintf(line,sizeof line,"SAFE  %d USD",int(Chapters::safeCash));shadowText(5,27,line,mint);
    }
    if((stage==191||stage==192)&&zoom){
        for(int x:{62,178})for(int y:{18,100})for(int i=0;i<10;i++){
            dot(x+(x<120?i:-i),y,0,0xffff);dot(x,y+(y<50?i:-i),0,0xffff);
        }
    }
    if(timeLeft>0){snprintf(line,sizeof line,"%d SEC",int(ceilf(timeLeft)));shadowText(5,16,line);}
    else if(remaining){
        snprintf(line,sizeof line,"%d LEFT",stage==JuryA||stage==JuryB?strikes[0]:remaining);
        shadowText(5,16,line);
    }
    if(noticeTime>0||saveWarning){
        const char* msg=saveWarning?"SD SAVE FAILED":notice;
        shadowText(max(1,120-int(strlen(msg))*3),46,msg,!strncmp(msg,"MISSION PASSED",14)?mint:0xffff);
    }
}
