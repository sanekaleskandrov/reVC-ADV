static bool hostile,riotMode,armedPeds,magnet,showChase,smoking;
static bool armedWomen,pickupGirl;
static float policeTimer,damageDelay,blast,arrestTime;
static void recoverPlayer(bool busted);
static void hurt(int retryAt=-1){
    if(health>0){
        if(driver<0){body.hit=.53f;body.vx-=1.8f*sinf(yaw);body.vy-=1.8f*cosf(yaw);}
        return;
    }
    if(driver>=0){
        actors[driver].parked=true;
        if(rideKind(actors[driver].model)<2)useCar();
        driver=-1;
    }
    health=motion=zoom=0;
    jumpSpeed=jumpHeight=speed=0;
    body.death=.001f;body.retryAt=retryAt;
    if(!pendingEffect)effect(168);
}
constexpr int officer=cars+pedSlots-1;
static int policeModel(){
    constexpr int type[]={10,10,10,70,31,61,0};
    return type[clamp(wanted,0,6)];
}
static int patrol=-1;
// Move along an unobstructed line on the street layer. A raised roof, a
// missing floor or a different bridge deck blocks both vision and fire.
static bool sight(const Actor& a,float x,float y,float z){
    float u=x-a.x,v=y-a.y;
    int steps=min(48,1+int(1.5f*max(fabsf(u),fabsf(v))));
    for(int i=1;i<steps;i++){
        float k=float(i)/steps;
        int h=elevation(a.x+u*k,a.y+v*k);
        if(h==noFloor||fabsf(h/32.f-a.z-(z-a.z)*k)>1.45f)return false;
    }
    // At ground level a car between the muzzle and the player is cover.
    // A car carrying the player is the target itself.
    float len2=u*u+v*v;
    if(len2>1)for(int i=0;i<cars;i++){
        auto& car=actors[i];
        if(!car.active||&a==&car||i==driver||fabsf(car.z-a.z)>1.4f)continue;
        float dx=a.x-car.x,dy=a.y-car.y;
        auto& h=spec(car.model);
        float s=sinf(car.angle),c=cosf(car.angle);
        // Intersect the actual sight segment with both local slabs. A shot
        // grazing the bonnet can miss the point nearest the car's centre.
        float near=.001f,far=.999f;
        auto crosses=[&](float p,float delta,float radius){
            if(fabsf(delta)<.0001f)return fabsf(p)<radius;
            float t0=(-radius-p)/delta,t1=(radius-p)/delta;
            near=max(near,min(t0,t1));far=min(far,max(t0,t1));
            return near<far;
        };
        if(crosses(dx*c-dy*s,u*c-v*s,h.width*.46f)&&
           crosses(dx*s+dy*c,u*s+v*c,h.length*.43f))return false;
    }
    return true;
}
static int patrolSlot(){
    int best=-1;float far=12*12;
    for(int i=1;i<cars;i++){
        auto& a=actors[i];
        if(i==driver||a.stun>0||a.clock>0||a.wreck)continue;
        if(!a.active)return i;
        float d=distance2(a,px,py);
        if(d>far){far=d;best=i;}
    }
    return best;
}
static void pursuit(Actor& a,float dt,float d){
    if(a.stun>0)return;
    bool moving=driver>=0&&fabsf(speed)>3;
    float lead=moving?clamp(d*.042f,0.f,1.15f)*speed:0;
    float tx=px+lead*sinf(yaw),ty=py+lead*cosf(yaw);
    // At range steer toward the next junction on the nearby traffic graph.
    // Refresh the waypoint twice a second; avoid a graph scan every frame.
    a.rest-=dt;
    if(a.rest<=0){
        a.rest=.5f;a.to=-1;
        if(d>16&&!sight(a,tx,ty,foot)){
            float cost=1e9f;
            for(int j=0;j<cars;j++){
                auto& b=actors[j];if(!b.active||b.parked||j==driver)continue;
                for(int n:{b.from,b.to}){
                    if(unsigned(n)>=carNodes)continue;
                    auto p=nodes[n];
                    float x=p.x/8.f,y=p.y/8.f,r=distance2(a,x,y);
                    float v=r*.55f+sq(tx-x)+sq(ty-y);
                    if(r>9&&r<1600&&v<cost&&fabsf(p.z/8.f-a.z)<2&&sight(a,x,y,p.z/8.f)){
                        cost=v;a.to=n;
                    }
                }
            }
        }
    }
    if(a.to>=0&&d>12){auto n=nodes[a.to];tx=n.x/8.f;ty=n.y/8.f;}
    float angle=atan2f(tx-a.x,ty-a.y);
    float turn=remainderf(angle-a.angle,6.2831853f);
    a.steer=clamp(turn,-.55f,.55f);
    Life::turnTo(a,angle,dt,clamp(3.2f-.13f*a.speed,.85f,3.2f));
    float target=min(8.f+2*wanted,sqrtf(max(0.f,d-(moving?2.8f:5.f))*14));
    for(int i=0;i<cars;i++){
        auto& b=actors[i];
        if(&b==&a||i==driver||!b.active||fabsf(a.z-b.z)>1.5f||distance2(b,a.x,a.y)>225)continue;
        float x=b.x-a.x,y=b.y-a.y,s=sinf(a.angle),c=cosf(a.angle),gap=x*s+y*c;
        if(gap<=0||fabsf(x*c-y*s)>2.35f)continue;
        target=min(target,sqrtf(15*max(0.f,gap-4.8f)));
        if(gap<8&&a.speed<3)a.angle+=copysignf(dt*1.35f,y*s-x*c);
    }
    target/=1+.85f*fabsf(turn);
    a.action=target<a.speed?.3f:0;
    a.speed+=clamp(target-a.speed,-10*dt,(4.5f+wanted*.5f)*dt);
    float move=min(d*.5f,dt*a.speed);
    if(move<=0)return;
    for(float side:{0.f,.65f,-.65f}){
        float x=a.x+move*sinf(a.angle+side),y=a.y+move*cosf(a.angle+side);
        int h=elevation(x,y);
        if(h==noFloor||fabsf(a.z-h/32.f)>.78f)continue;
        a.x=x;a.y=y;a.z=h/32.f;a.roll+=move*2.85f;
        if(side)a.angle+=side*.35f;
        return;
    }
    a.speed=0;a.action=.35f;a.angle+=dt*1.35f;
}
static bool streetLife(float dt){
    damageDelay-=dt;blast=max(0.f,blast-dt);
    for(int k=0;k<cars;k++){
        auto& car=actors[k];if(!car.active||car.wreck||car.hits<1000)continue;
        blast=.5f;effect(47);
        Life::alarm(car.x,car.y,car.z,Life::Explosion);
        bool mine=driver==k;
        if(mine){
            Stunt::id=-1;taxiLift=0;
            speed=0;driver=-1;
            health-=45;
            if(health<=0){car.active=false;hurt();return false;}
            if(!k&&reservedCar){restartStage(stage);message("CAR DESTROYED  RETRY");return false;}
        }else if(!car.parked){
            if(car.weaponKill)streetKill();
            eject(car,car.angle,7,car.weaponKill);
        }
        if(k==0&&reservedCar)car.hits=0;
        else if(mine||Ramp::is(3))car.active=false;
        else{car.wreck=car.parked=true;car.timer=12;car.speed=car.stun=0;}
    }
    if(wanted&&chaseTime<5){
        // A visible suspect must break contact before losing the last few
        // seconds of a star. Reuse the same cover rules as the weapon check.
        auto& guard=actors[officer];
        const Actor* observer=guard.active&&guard.model==15&&!guard.down&&!guard.stun?
            &guard:patrol>=0&&patrol!=driver&&actors[patrol].active&&!actors[patrol].wreck?
            &actors[patrol]:nullptr;
        if(observer&&distance2(*observer,px,py)<22*22&&fabsf(observer->z-foot)<2&&sight(*observer,px,py,foot))
            chaseTime=5;
    }
    if(wanted&&((chaseTime-=dt)<=0)){wanted--;chaseTime=15;}
    if(!wanted&&patrol>=0){
        if(driver!=patrol)actors[patrol].speed=0;
        patrol=-1;
    }
    if(patrol>=0&&(!actors[patrol].active||actors[patrol].wreck||driver==patrol||distance2(actors[patrol],px,py)>85*85)){
        patrol=-1;policeTimer=3;
    }
    if(wanted&&patrol<0&&(policeTimer-=dt)<=0){
        policeTimer=3;
        int k=patrolSlot();
        for(int j=0;k>=0&&j<12;j++){
            float angle=yaw+3.14f+j*.52f;
            float x=px+24*sinf(angle),y=py+24*cosf(angle);
            int h=elevation(x,y);
            if(h==noFloor||fabsf(foot-h/32.f)>2||!Life::clearCars(x,y,h/32.f))continue;
            patrol=k;actors[k]=place({x,y,h/32.f},getModel(k,policeModel())?cars+k:2,angle+3.14f);
            break;
        }
    }
    int harm=0;
    bool caught=false;
    auto& guard=actors[officer];
    if(!wanted&&guard.model==15&&guard.down<=0)guard.active=false;
    if(patrol>=0){
        auto& cop=actors[patrol];
        float x=px-cop.x,y=py-cop.y,d=sqrtf(x*x+y*y);
        bool deployed=guard.active&&guard.model==15;
        if(deployed&&guard.down>0&&!guard.recover){
            // A new officer must arrive in another car after the delay.
            cop.speed=0;patrol=-1;policeTimer=5;
        }else if(!deployed)pursuit(cop,dt,d);
        if(!deployed&&d<9&&cop.speed<2&&!cop.stun&&fabsf(speed)<3&&fabsf(foot-cop.z)<2&&guard.down<=0){
            for(float side:{-1.f,1.f}){
                float out=side*(spec(cop.model).width*.5f+.45f);
                float u=cop.x+out*cosf(cop.angle),v=cop.y-out*sinf(cop.angle),z=cop.z;
                if(!Life::canWalk(u,v,cop.z,z)||!Life::clearCars(u,v,z))continue;
                guard=place({u,v,z},15,atan2f(px-u,py-v));cop.speed=0;cop.action=.5f;
                break;
            }
        }
        if(deployed&&distance2(guard,px,py)>38*38&&guard.down<=0){
            guard.active=false;patrol=-1;policeTimer=1;
        }
    }
    if(wanted&&guard.active&&guard.model==15&&guard.down<=0&&guard.stun<=0){
        float dx=px-guard.x,dy=py-guard.y,d=hypotf(dx,dy);
        float dir=atan2f(dx,dy);
        bool visible=d<18&&fabsf(foot-guard.z)<1.8f&&sight(guard,px,py,foot);
        bool shoot=visible&&wanted>=2&&d>3&&d<9+wanted*1.4f;
        if(shoot){
            Life::turnTo(guard,dir,dt,5);
            Life::play(guard,Life::Aim);
        }else if(d>1.3f){
            Life::step(guard,dir,min(dt*(3.25f+.2f*wanted),d-1.3f),guard.z,Life::Run,dt);
        }else if(!guard.action)Life::play(guard,Life::Aim);
        if(fabsf(foot-guard.z)<1.8f){
            caught=visible&&d<(driver<0?1.8f:3.f)&&fabsf(speed)<.8f&&!jumpHeight;
            if(shoot&&guard.clock>.38f&&fabsf(remainderf(dir-guard.angle,6.2831853f))<.25f&&damageDelay<=0){
                harm=2+wanted;gunSound(wanted>=4?26:17);guard.clock=0;
            }
        }
    }
    arrestTime=caught?arrestTime+dt:0;
    if(driver<0&&!body.death)for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
        auto& a=actors[i];
        if(!a.active||a.down||a.stun||a.state!=Life::Confront||fabsf(foot-a.z)>1.4f)continue;
        if(!a.action&&!a.rest&&distance2(a,px,py)<2.6f){
            Life::play(a,Life::Swing,.68f);a.rest=1.35f;
        }
        // Resolve contact once on the extending arm. Moving out of reach
        // during the wind-up avoids the blow.
        if(a.anim==Life::Swing&&a.clock>=.27f&&a.clock-dt<.27f&&
           distance2(a,px,py)<3.05f&&damageDelay<=0){
            harm=max(harm,int(Life::statsFor(a.model).power)*7/32);effect(168);
        }
    }
    if(hostile||riotMode||magnet||armedWomen||pickupGirl)for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
        auto& a=actors[i];if(!a.active||a.down>0||a.stun>0)continue;
        if(pickupGirl&&driver>=0&&!passenger.active&&a.model==1&&distance2(a,px,py)<25){
            passenger=a;aboard=true;a.active=false;continue;
        }
        auto& target=actors[cars+(i-cars+1)%pedSlots];
        bool enemy=(riotMode||(armedWomen&&a.model==1))&&target.active&&target.down<=0;
        if(!enemy&&!hostile&&(!magnet||a.model!=1))continue;
        float dx=(enemy?target.x:px)-a.x,dy=(enemy?target.y:py)-a.y;
        float d=sqrtf(dx*dx+dy*dy);
        if(d>32)continue;
        a.angle=atan2f(dx,dy);
        if(d>1.3f)Life::step(a,a.angle,min(3*dt,d-1.3f),a.z,Life::Run,dt);
        if(d<((armedPeds||(armedWomen&&a.model==1))?14.f:1.55f)&&damageDelay<=0){
            if(enemy||hostile)Life::play(a,armedPeds||armedWomen?Life::Aim:Life::Swing,.65f);
            if(enemy){knockDown(target,a.angle,3,true);damageDelay=.6f;}
            else if(hostile&&driver<0)harm=armedPeds?16:6;
        }
    }
    if(harm&&damageDelay<=0){
        int absorb=min(armour,harm);armour-=absorb;health-=harm-absorb;
        damageDelay=1;
        hurt();if(health<=0)return false;
    }
    return true;
}
static bool spawnVehicle(int id){
    int slot=driver==1?2:1;
    for(int j=0;j<16;j++){
        float angle=yaw+(j&1?-1:1)*((j+1)/2)*.4f;
        float dist=driver<0?4.3f:7.f;
        float x=px+sinf(angle)*dist,y=py+cosf(angle)*dist;
        int h=elevation(x,y);
        bool boat=id>=77&&id<87;
        if(boat){if(!sea(x,y)||(h!=noFloor&&h>208)||driver>=0)continue;h=192;}
        else if(h==noFloor||fabsf(foot-h/32.f)>1)continue;
        if(!getModel(slot,id))return false;
        actors[slot]=place({x,y,h/32.f},cars+slot,yaw);
        return true;
    }
    return false;
}
static void tools(int id){
    constexpr int packs[][9][2]={
        {{259,1},{264,1},{272,10},{274,100},{277,50},{281,150},{276,120},{285,25},{288,200}},
        {{268,1},{270,10},{275,40},{279,25},{283,100},{280,150},{286,21},{287,5}},
        {{269,1},{270,10},{275,40},{278,30},{284,100},{280,150},{286,21},{290,500}}
    };
    for(auto& item:packs[id])weapon(item[0],item[1]);
}
static const char* const codes[]={
    "PANZER","TRAVELINSTYLE","THELASTRIDE","ROCKANDROLLCAR","RUBBISHCAR","GETTHEREQUICKLY",
    "GETTHEREFAST","BETTERTHANWALKING","GETTHEREFASTINDEED","GETTHEREAMAZINGLYFAST",
    "LOOKLIKELANCE","IWANTBIGTITS","MYSONISALAWYER","ILOOKLIKEHILARY","ROCKANDROLLMAN",
    "ONEARMEDBANDIT","IDONTHAVETHEMONEYSONNY","FOXYLITTLETHING","WELOVEOURDICK","CHEATSHAVEBEENCRACKED",
    "APLEASANTDAY","ABITDRIEG","CATSANDDOGS","CANTSEEATHING","ALOVELYDAY",
    "THUGSTOOLS","PROFESSIONALTOOLS","NUTTERTOOLS","ASPIRINE","PRECIOUSPROTECTION",
    "YOUWONTTAKEMEALIVE","LEAVEMEALONE","LIFEISPASSINGMEBY","ONSPEED","BOOOOOORING",
    "WHEELSAREALLINEED","GRIPISEVERYTHING","AHAIRDRESSERSCAR","IWANTITPAINTEDBLACK","MIAMITRAFFIC",
    "LOADSOFLITTLETHINGS","BIGBANG","STILLLIKEDRESSINGUP","DEEPFRIEDMARSBARS","PROGRAMMER",
    "FIGHTFIGHTFIGHT","NOBODYLIKESME","OURGODGIVENRIGHTTOBEARARMS","FANNYMAGNET","CHASESTAT",
    "ICANTTAKEITANYMORE","CERTAINDEATH","COMEFLYWITHME","SEAWAYS","AIRSHIP",
    "GREENLIGHT","CHICKSWITHGUNS","HOPINGIRL",
    "KANGAROO","PEDDEBUG","CARSAREHELI","SPIDERCAR","NOSEABEDCHEAT","WATERLAYERSCHEAT","HESOYAM"
};
static bool applyCode(const char* code){
    constexpr const char* types[]={"CAR","BIKE","BOAT","AIR","SPECIAL"};
    constexpr int bases[]={0,71,77,87,94,102};
    for(int k=0;k<5;k++){
        int len=strlen(types[k]);if(strncmp(code,types[k],len))continue;
        auto p=code+len;if(*p<'1'||*p>'9')continue;
        int n=*p++-'0';
        if(*p){if(*p<'0'||*p>'9'||p[1])return false;n=n*10+*p-'0';}
        return n<=bases[k+1]-bases[k]&&spawnVehicle(bases[k]+n-1);
    }
    unsigned id=0;
    while(id<ARRAY_SIZE(codes)&&strcmp(codes[id],code))id++;
    if(id<10)return spawnVehicle(id);
    if(id<20)return outfit(3+id-10);
    if(id<25)weather=id-20;
    else if(id<28)tools(id-25);
    else switch(id){
    case 28:health=maxHealth();if(driver>=0)actors[driver].hits=0;break;
    case 29:armour=maxArmour();break;
    case 30:crime(2);break;
    case 31:clearWanted();break;
    case 32:fastClock=!fastClock;break;
    case 33:gameSpeed=min(2.f,gameSpeed*2);break;
    case 34:gameSpeed=max(.25f,gameSpeed*.5f);break;
    case 35:onlyWheels=!onlyWheels;break;
    case 36:gripCheat=!gripCheat;break;
    case 37:case 38:{int paint=id==37?0xfb7b:0x1082;paintOverride=paintOverride==paint?0:paint;break;}
    case 39:madTraffic=!madTraffic;break;
    case 40:wideTyres=!wideTyres;break;
    case 41:
        for(int k=0;k<cars;k++)if(!reservedCar||k)actors[k].active=false;
        if(!reservedCar||driver!=0){driver=-1;speed=taxiLift=0;Stunt::id=-1;}
        blast=.5f;effect(47);break;
    case 42:return outfit((outfitId+1)%3);
    case 43:bodyScale=1.26f;break;
    case 44:bodyScale=.7f;break;
    case 45:riotMode=!riotMode;break;
    case 46:hostile=!hostile;break;
    case 47:armedPeds=!armedPeds;break;
    case 48:magnet=!magnet;break;
    case 49:showChase=!showChase;break;
    case 50:health=0;hurt(stage);break;
    case 51:smoking=!smoking;break;
    case 52:flyingCars=!flyingCars;break;
    case 53:seaways=!seaways;break;
    case 54:flyingBoats=!flyingBoats;break;
    case 55:greenLight=!greenLight;break;
    case 56:armedWomen=!armedWomen;break;
    case 57:pickupGirl=!pickupGirl;break;
    case 58:highJump=!highJump;break;
    case 59:pedInfo=!pedInfo;break;
    case 60:heliCars=!heliCars;break;
    case 61:spiderCar=!spiderCar;break;
    case 62:noBed=!noBed;break;
    case 63:waterLayers=(waterLayers+1)%6;break;
    case 64:{
        health=maxHealth();armour=maxArmour();
        if(driver>=0)actors[driver].hits=0;
        int gift=min(250000,0xffffff-streetMoney);
        streetMoney+=gift;score+=gift;
        break;
    }
    default:return false;
    }
    return true;
}
