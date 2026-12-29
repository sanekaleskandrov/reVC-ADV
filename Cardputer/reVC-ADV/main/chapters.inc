// The remainder of the campaign uses one 512-byte record per exterior objective.
// The completion opcode and the payout are independently checked in main.scm.
namespace Chapters {
enum Task{Meet,Take,Hit,Shoot,Car,Drive,Race,Save,Escort,Break,Defend,DropOff,Boss,Photo};
constexpr const char* hints[]={"ENTER MEET","E TAKE","E FIGHT","E SHOOT","F TAKE CAR","DRIVE","RACE","E RESCUE",
    "ESCORT","E DESTROY","E DEFEND","E DELIVER","E ATTACK","E PHOTO"};
struct Record{
    uint32 passed,reward,cash,amount;
    int16 sx,sy,x,y;
    uint8_t task,mission,chapter,part,parts,count,height,pad;
    char title[24],key[8];
    int16 dots[96][2];
};
static_assert(sizeof(Record)==448);
static Record r;
static Target goal;
static int finish=Passed;
static bool fightMode;
struct Course{int stage;const int16 (*pt)[2];int count;};
static constexpr Course courses[]={
    {52,sea52,ARRAY_SIZE(sea52)},{55,sea55,ARRAY_SIZE(sea55)},
    {122,sea122,ARRAY_SIZE(sea122)},{123,sea123,ARRAY_SIZE(sea123)},{124,sea124,ARRAY_SIZE(sea124)}
};
static const Course* course;
static bool airborne;
static bool qualified;
static float fuse,safeCash;
static const char* taskHint(){
    if(stage==205)return "E SHOOTING RANGE";
    if(stage==92||stage==149)return "E PLANT BOMB";
    if(stage==240)return "E STOP LANCE";
    if(stage==242)return "E STOP SONNY";
    if(stage==214)return "E TAKE CASH";
    if(stage==70||stage==71)return "SAVE LANCE";
    if(stage==60)return "E GOLF CLUB";
    if(stage==155)return "RAM THE CAR";
    if(stage>=82&&stage<=84)return "E BREAK GLASS";
    if(r.task==Photo)return "B AIM E PHOTO";
    return hints[r.task];
}
static int airModel(int s){
    if(s==42||s==43)return 88;
    if(s==63||s==64)return 98;
    if(s>=140&&s<=142)return 96;
    if(s>=187&&s<=189)return 93;
    return -1;
}
static const char* airHint(){
    return stage<44?"E GUNNER":stage<=64?"E PLANT BOMB":stage<=142?"E DROP BOMB":"FLY THROUGH";
}
static int buoy;
static void nextBuoy(){
    auto p=course->pt[++buoy];
    goal={p[0]+.5f,p[1]+.5f,6};
}
static bool launch(int value){
    course=nullptr;
    for(auto& c:courses)if(c.stage==value){
        if(!getModel(0,value==52||value==55?77:78))return false;
        course=&c;buoy=0;
        px=c.pt[0][0]+.5f;py=c.pt[0][1]+.5f;foot=6;
        if(!loadCell(cellFor(px,py))){storyFail("Launch cell");return true;}
        timeLeft=65;r.count=0;
        for(int i=1;i<c.count;i++){
            auto a=c.pt[i-1],b=c.pt[i];
            float dx=b[0]-a[0],dy=b[1]-a[1],dist=sqrtf(dx*dx+dy*dy);
            timeLeft+=dist*.18f;
            int n=1+int(dist/28);
            for(int j=1;j<=n&&r.count<96;j++){
                auto p=r.dots[r.count++];p[0]=a[0]+dx*j/n;p[1]=a[1]+dy*j/n;
            }
        }
        nextBuoy();yaw=atan2f(goal.x-px,goal.y-py);
        speed=0;driver=0;reservedCar=true;
        actors[0]=place({px,py,foot},cars,yaw);
        return true;
    }
    return false;
}
static void init(){
    auto fp=openData("chapters.bin");
    if(!fp)return;
    uint32 h[4];
    if(bulkRead(fp,h,16,0)&&!memcmp(h,"VCE1",4)&&h[1]==206&&h[2]==49&&h[3]==322500&&sized(fp,207*512))
        finish=Passed+206;
    fclose(fp);
}
static bool read(int value){
    auto fp=openData("chapters.bin");
    bool ok=bulkRead(fp,&r,sizeof r,512*(1+min(value,finish-1)-Passed));
    if(fp)fclose(fp);
    if(!ok||r.task>Photo||r.mission>=96||r.chapter>=49||r.part>=r.parts||r.count>96||!r.height||
       !memchr(r.title,0,sizeof r.title)||r.cash>322500||r.amount>50000||r.passed>=S::limit||r.reward>=S::limit)
        return storyFail("Chapter data");
    goal={r.x+.5f,r.y+.5f,(int(r.height)-32)*.25f,3,3,3,r.passed};
    return true;
}
static int carType(){
    switch(r.mission){
    case 10:return 0; // Rhino
    case 28:return 93;
    case 53:case 55:return 73;
    case 30:return 71;
    case 23:return 39;
    case 15:case 56:return 11; // drive to the launch point if marine data is missing
    case 33:return 10;
    case 72:case 73:case 74:return 11;
    case 65:return 3;
    case 59:return 20;
    default:return 23;
    }
}
static int character(int op,int i=0){
    if(op==Meet){
        switch(r.mission){
        case 10:case 11:return Ped::igcolon;
        case 12:case 13:case 14:case 15:return Ped::igdiaz;
        case 16:case 31:case 32:case 33:return Ped::igbuddy;
        case 21:case 22:case 23:case 24:return Ped::igken;
        case 25:case 26:return Ped::igphil;
        case 52:return Ped::igken;
        case 53:case 54:case 55:return Ped::bka;
        case 56:case 57:case 58:case 59:return Ped::cba;
        case 63:case 64:case 65:return Ped::igjezz;
        default:return Ped::hmori;
        }
    }
    if(op==Save||op==Escort){
        switch(r.mission){
        case 21:return Ped::igalscb;
        case 26:return Ped::igphil3;
        case 27:return Ped::igcandy;
        case 57:return Ped::cbb;
        case 63:return Ped::igmerc;
        case 72:return Ped::wmybu;
        default:return Ped::igbuddy;
        }
    }
    if(op==Photo)return Ped::igcandy;
    if(op==Boss){
        if(r.mission==52)return r.part==2?Ped::igbudy3:Ped::igsonny;
        if(r.mission==16)return Ped::igdiaz;
        if(r.mission==67)return Ped::courier;
        return Ped::gda;
    }
    if(r.mission==24)return i?Ped::swat:Ped::cop;
    if(r.mission==52)return i%2?Ped::sga:Ped::sgb;
    if(r.mission==18)return Ped::wmygo;
    return i%2?Ped::hnb:Ped::hna;
}
static void setup(int value,bool resume){
    stage=value;setupCast();passenger={};aboard=false;fightMode=false;
    progressMade=7+r.chapter+(value==finish);
    score=3450+streetMoney-expenses+r.cash+(value==finish?r.amount:0);
    course=nullptr;airborne=false;
    if(value==finish){strcpy(passedName,"FIN_1");return;}
    memcpy(script.name,r.key,8);script.name[8]=0;
    script.at=r.passed;script.cmd=COMMAND_REGISTER_MISSION_PASSED;
    int op=r.task;
    qualified=false;
    if(value==205){fightMode=true;return;}
    if(value==60){weapon(261,1);magazine();}
    if(value==145){weapon(285,30);magazine();}
    if(value==70||value==71)timeLeft=value==70?420.f:90.f;
    if(value==93||value==215)crime(5);
    if(value>=136&&value<=138)crime(value==136?2:1);
    if(value>=117&&value<=119)fuse=16;
    if(value==239||value==241)safeCash=30000;
    if(launch(value)){message("BOAT  FOLLOW THE BUOYS");return;}
    int air=airModel(value);
    if(air>=0&&getModel(0,air)){
        airborne=true;reservedCar=true;driver=0;speed=0;box={};
        yaw=atan2f(goal.x-px,goal.y-py);
        actors[0]=place({px,py,foot},cars,yaw);
        r.count=0;timeLeft=90+.21f*hypotf(goal.x-px,goal.y-py);
        if(value<=142){
            castCars=1;cast[0]=place(goal,4);remaining=value<44?3:value<65?2:1;
        }
        message(airHint());return;
    }
    if(op==Car){
        if(driver==0){driver=-1;speed=0;}
        reservedCar=true;
        bool pier=value==54||value==121;
        actors[0]=place(goal,getModel(0,pier?77:carType())?cars:3,yaw);
        if(pier&&rideKind(actors[0].model)==2){
            auto p=value==54?sea55[0]:sea122[0];
            actors[0].x=p[0]+.5f;actors[0].y=p[1]+.5f;actors[0].z=6;
        }
    }
    if(op==Race||op==Drive||value==155){
        if(driver<0){
            // A retry starts at the last checkpoint. Keep the vehicle within reach.
            actors[0]=place({px,py,foot},getModel(0,carType())?cars:3,yaw);
        }
        if(op==Race)timeLeft=50+sqrtf(sq(goal.x-px)+sq(goal.y-py))*.38f;
        if(r.mission==65||r.mission==10||r.mission==23||r.mission==53||r.mission==55){
            reservedCar=true;
        }
    }
    if(op==Save||op==Photo||op==Meet)cast[0]=place(goal,character(op));
    if(op==Escort)passenger=place({px-1,py,foot},character(op));
    fightMode=op==Shoot||op==Boss||op==Defend||op==Hit||op==Break;
    if(fightMode){
        if(r.mission==31){
            remaining=3;
            if(equipped<16||bullets[equipped]<8){weapon(282,60);magazine();}
            return;
        }
        castCars=op==Break;
        remaining=op==Defend?4:op==Shoot?3:1;
        for(int i=0;i<remaining;i++){
            auto& a=cast[i];a=place(goal,castCars?4:character(op,i),3.14f);
            a.x+=i==1?-2:i==2?2:0;a.y+=i==3?3:0;
            strikes[i]=op==Boss?8:op==Break?5:op==Hit?3:2;
        }
        if(op!=Hit&&(equipped<12||bullets[equipped]<12)){equipped=18;bullets[18]=max(60,bullets[18]);}
    }
    if(resume||!r.part)message(r.title);
}
static bool verify(){
    if(!openScm())return false;
    uint32 start=S::word(script.missionTable+4*r.mission),end=S::word(script.missionTable+4*r.mission+4);
    uint32 pc=r.passed;
    if(pc<start||pc+10>end)fail("Chapter address");
    expectOp(pc,COMMAND_REGISTER_MISSION_PASSED);
    char code[9]={};for(int i=0;i<8;i++)code[i]=S::Read1ByteFromScript(&pc);
    if(strncmp(code,r.key,8))fail("Chapter key");
    if(r.reward){
        pc=r.reward;
        if(pc<start||pc>=end)fail("Reward address");
        expectOp(pc,COMMAND_ADD_SCORE);script.CollectParameters(&pc,2);
        if(ScriptParams[0]||uint32(ScriptParams[1])!=r.amount)fail("Chapter cash");
    }else if(r.amount)fail("Missing reward");
    if(!endScm())return false;
    memcpy(passedName,code,9);return true;
}
static bool combat(unsigned keys,float dt){
    if(r.mission==31){
        if(driver>=0||!(keys&Action)||shotFlash>0||sq(px-goal.x)+sq(py-goal.y)>sq(equipped>=16?22.f:3.f))return false;
        if(equipped>=16)fireRound();
        effect(174);shotFlash=.32f;return --remaining==0;
    }
    if(stage==155){
        if(driver<0||distance2(cast[0],px,py)>20||fabsf(speed)<2||shotFlash>0)return false;
        shotFlash=.6f;effect(137);
        strikes[0]-=max(1,int(fabsf(speed)*.35f));speed*=-.2f;
        if(strikes[0]>0)return false;
        blast=.5f;return true;
    }
    int target=-1;float best=1e8f;
    hurtTimer-=dt;
    for(int i=0;i<4;i++){
        auto& a=cast[i];if(!a.active)continue;
        float d=distance2(a,px,py);
        if(!castCars&&d<400){
            a.angle=atan2f(px-a.x,py-a.y);
            if(d>3&&(r.task==Hit||r.task==Defend)){
                float step=dt*1.6f;
                float x=a.x+step*sinf(a.angle),y=a.y+step*cosf(a.angle);
                int h=elevation(x,y);
                if(h!=noFloor&&fabsf(a.z-h/32.f)<1){a.x=x;a.y=y;a.z=h/32.f;Life::move(a,Life::Walk,step);}
            }
            if(d<(r.task==Hit?3:225)&&hurtTimer<=0){
                Life::play(a,r.task==Hit?Life::Swing:Life::Aim,.64f);
                int damage=r.task==Boss?14:7,shield=min(damage,armour);
                armour-=shield;health-=damage-shield;hurtTimer=.85f;
                hurt(stage);
            }
        }
        if(d<best){best=d;target=i;}
    }
    if(health<=0)return false;
    if(target<0||driver>=0||!(keys&Action)||punch>0||shotFlash>0)return false;
    auto& a=cast[target];
    bool gun=equipped>=12&&bullets[equipped]>0;
    if(best>(gun?min(900.f,sq(weapons[equipped].range)):castCars?12.f:6.f))return false;
    if(best>.01f)yaw=atan2f(a.x-px,a.y-py)-(zoom?0.f:.15f);
    int damage=1;
    gunSound(equipped);
    if(gun){
        Life::alarm(px,py,foot,Life::Gun);
        auto& w=weapons[equipped];damage=clamp(w.damage/30,1,5);
        shotFlash=max(.12f,w.delay*.001f);
        fireRound();
    }else punch=.45f;
    if((strikes[target]-=damage)>0){if(!castCars)Life::play(a,Life::Hit,.5f);return false;}
    if(castCars){blast=.45f;effect(47);}
    else collapse(a);
    a.active=false;return --remaining==0;
}
static void tick(unsigned keys,unsigned pressed,float dt){
    if(stage>=finish)return;
    float d=sq(goal.x-px)+sq(goal.y-py);
    if((stage==70||stage==71)&&(timeLeft-=dt)<=0){retry(stage,"LANCE LOST  RETRY");return;}
    if(stage==239||stage==241){
        if(d>18*18)safeCash-=dt*500;
        if(safeCash<=0){retry(stage,"SAFE EMPTY  RETRY");return;}
    }
    if(stage>=117&&stage<=119){
        fuse=clamp(fuse+(driver==0&&fabsf(speed)>5?dt*2:-dt),0.f,16.f);
        if(fuse<=0){retry(stage,"BOMB EXPLODED  RETRY");return;}
    }
    if(airborne){
        if(driver!=0||(timeLeft-=dt)<=0){retry(stage,"FLIGHT RETRY");return;}
        if(d>sq(stage<44?32.f:stage<=64?9.f:18.f))return;
        if(stage<=142){
            if(!(keys&Action)||shotFlash>0)return;
            if(stage<=64&&stage>=63&&foot>goal.z+8){message("DESCEND  SPACE");return;}
            shotFlash=.5f;blast=.32f;effect(stage<44?74:47);
            if(--remaining>0){
                if(stage>=63){goal.x+=12;cast[0].x+=12;}
                return;
            }
        }
        if(airModel(stage+1)<0){
            actors[0].active=false;driver=-1;speed=0;px=r.x+.5f;py=r.y+.5f;foot=goal.z;
            if(!loadCell(cellFor(px,py))){storyFail("Landing cell");return;}
        }
    }else if(course){
        if((timeLeft-=dt)<=0){retry(stage,"TIME UP");return;}
        if(driver!=0||d>100)return;
        if(buoy+1<course->count){nextBuoy();return;}
        if(stage!=122&&stage!=123){
            driver=-1;speed=0;px=r.x+.5f;py=r.y+.5f;foot=(int(r.height)-32)*.25f;
            if(!loadCell(cellFor(px,py))){storyFail("Pier cell");return;}
        }
    }else if(stage==205){
        if(!qualified){
            if(driver>=0||d>64||!(pressed&Action))return;
            if(Room::enter(13))Room::startRange();else message("CHECK ROOMS BIN");
            return;
        }
    }else if(fightMode){if(!combat(keys,dt))return;}
    else if(r.task==Race||r.task==Drive){
        if(r.task==Race&&(timeLeft-=dt)<=0){retry(stage,"TIME UP");return;}
        if(reservedCar&&driver!=0){if(noticeTime<=0)message("F USE THE MISSION VEHICLE");return;}
        if(driver<0||d>64)return;
    }else if(r.task==Car){
        if(driver!=0&&!((stage==54||stage==121)&&d<25&&(pressed&Use)&&rideKind(actors[0].model)==2))return;
    }else if(r.task==Escort){
        if(distance2(passenger,px,py)>900){retry(stage,"PASSENGER LOST");return;}
        if(d>36||distance2(passenger,px,py)>25||fabsf(speed)>1)return;
    }else if(r.task==Photo){
        float toward=(goal.x-px)*sinf(yaw)+(goal.y-py)*cosf(yaw);
        if(!(keys&AimKey)||!(pressed&Action)||d>625||(d>2&&toward<.985f*sqrtf(d)))return;
        effect(17);
    }else{
        if(d>16)return;
        if(driver>=0){message("F EXIT FIRST");return;}
        if(!(pressed&(r.task==Meet?Start:Action)))return;
    }
    bool complete=r.part+1==r.parts;
    if(complete&&!verify())return;
    int payout=r.amount;
    int intro=r.task==Meet?r.mission:0;
    if(!read(stage+1))return;
    setup(stage+1,false);
    if(complete){
        static char line[40];
        snprintf(line,sizeof line,"MISSION PASSED  %d USD",payout);
        message(stage==finish?"FINALE PASSED  FREE ROAM":line);
    }else message(course?"BOAT  FOLLOW THE BUOYS":airborne?airHint():taskHint());
    checkpoint();
    if(intro)briefing(intro);
    else switch(stage){
    case 55:bonusScene(3);break;
    case 77:bonusScene(1);break;
    case 81:bonusScene(4);break;
    case 171:bonusScene(75);break;
    case 179:bonusScene(77);break;
    case 205:bonusScene(5);break;
    case 211:bonusScene(6);break;
    case 227:bonusScene(7);break;
    case 243:bonusScene(9);break;
    }
}
}
