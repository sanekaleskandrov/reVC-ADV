// Runtime models are either built in or refer to a live fleet slot.
// The SD tables and saved garage IDs always use the original five-car prefix.
struct Actor{
    float x,y,z,angle,speed,step,roll,steer;
    int from,to,model;
    bool active,parked;
    int hits,paint;
    float down,vx,vy,stun;
    float timer,rest,clock,action,turn;
    uint8_t anim=8,state,partner;
    bool recover,wreck,weaponKill;
};
constexpr int cars=11,pedSlots=12,fixedCars=5;
static_assert(cars<=pedSlots && ARRAY_SIZE(handling)==fixedCars);
static Actor actors[cars+pedSlots];
static Actor passenger;
static bool aboard;
static int driver=-1;
static float speed,spawnTimer;
static unsigned sequence;
static bool useHeld;
static bool reservedCar;
static int pendingEffect;
static void effect(int id){pendingEffect=id;}
static void gunSound(int weapon){
    constexpr int sound[]={47,47,47,59,50,88,74,66,85,66,74,54,54,54,90,57,57,59,62,68,82};
    effect(weapon>=12&&weapon<=32?sound[weapon-12]:weapon==7?174:weapon==6?165:weapon==5?173:167);
}
static float sq(float x){return x*x;}
static float distance2(const Actor& a,float x,float y){return sq(a.x-x)+sq(a.y-y);}
struct VehicleRecord{
    Handling h;WheelSet wheels;char name[12];uint16 count,materials;int id,index;
};
static_assert(sizeof(VehicleRecord)==176);
static VehicleRecord fleet[cars];
static FILE* garageFile;
static int weather,paintOverride;
static bool onlyWheels,wideTyres,fastClock,gripCheat,madTraffic;
static bool seaways,flyingCars,flyingBoats,greenLight;
static bool highJump,heliCars,spiderCar,pedInfo;
static float jumpHeight,jumpSpeed;
static bool medicDone,iceDone;
struct Body{
    float vx,vy,hit,land,death;
    int retryAt;
    float stride,stopped,running,idle,fight;
    int combo;
    bool reverse,rightFoot,tired;
    void accelerate(int dir,int clip,bool crouch,bool wet,float dt){
        float target=dir*(crouch?.85f:clip==2?(medicDone?6.f:4.8f):1.55f)*(wet?.75f:1.f);
        float x=target*sinf(yaw)-vx,y=target*cosf(yaw)-vy;
        float limit=dt*(jumpHeight>0?2.3f:wet?6.f:!dir?21.f:clip==2?14.f:12.f);
        if(dir&&!jumpHeight){
            // A planted foot slows a reversal before the next push-off.
            if((x+vx)*vx+(y+vy)*vy<0)limit*=1.32f;
            if(land>0)limit*=.62f;
            if(hit>0)limit*=.48f;
        }
        float ratio=min(1.f,limit/max(.0001f,sqrtf(x*x+y*y)));
        vx+=x*ratio;vy+=y*ratio;
    }
};
static Body body;
static int stage;
static float signalClock;
static int rideKind(int model);
struct Transmission{
    float input,slip,spin;int gear;
    float accel,shift,bank,pitch,heave,rollRate,pitchRate,bounce,skid;
    int sliding;
    float wheel[6],contact[6],cameraLag,extension;
};
static Transmission box;
#include "extras.inc"
struct CityStats{uint32 imports,shops,jumps[2];};
static CityStats stats;
static int taxiFares;
static float taxiLift;
static bool braking,siren;
static bool taxiModel(int id){return id==11||id==38||id==46||id==59;}
static int listCount(){return __builtin_popcount(stats.imports)/6;}
static int jumpCount(){return __builtin_popcount(stats.jumps[0])+__builtin_popcount(stats.jumps[1]);}
static bool jumped(int i){return stats.jumps[i/32]&(1u<<(i%32));}
static int nearRamp(){
    float best=12*12;int r=-1;
    for(int i=0;i<36;i++){
        auto p=stuntJumps[i];
        float d=sq(px-p.x-.5f)+sq(py-p.y-.5f);
        if(d<best){best=d;r=i;}
    }
    return r;
}
namespace Stunt {
static int id=-1;
static float elapsed,duration,x,y,z,land;
static void reward(int);
static bool advance(unsigned keys,float dt){
    if(id<0){
        if(!(keys&Jump)||speed<4||rideKind(actors[driver].model)>1)return false;
        int i=nearRamp();if(i<0)return false;
        auto p=stuntJumps[i];
        float dx=p.u+.5f-px,dy=p.v+.5f-py;
        int h=elevation(p.u+.5f,p.v+.5f);
        if(h==noFloor||dx*dx+dy*dy<16)return false;
        x=px;y=py;z=foot;land=h/32.f;elapsed=0;id=i;
        duration=clamp(sqrtf(dx*dx+dy*dy)/max(speed,18.f),1.25f,3.8f);
        yaw=atan2f(dx,dy);box={};box.gear=1;
    }
    auto p=stuntJumps[id];
    elapsed+=dt;
    float t=min(1.f,elapsed/duration);
    float u=x+(p.u+.5f-x)*t,v=y+(p.v+.5f-y)*t;
    if(!loadCell(cellFor(u,v))){id=-1;return false;}
    px=u;py=v;foot=z+(land-z)*t+4*t*(1-t)*(4+duration*1.6f);
    auto& a=actors[driver];a.x=u;a.y=v;a.z=foot;a.angle=yaw;a.roll+=dt*speed;
    if(t>=1){
        int i=id;id=-1;foot=land;speed*=.75f;effect(137);
        if(!jumped(i))reward(i);
    }
    return true;
}
}
#include "rampage.inc"
namespace Ramp{
static int current=-1,left,previous;
static float seconds;
static uint32 done[2];
static bool passed(int i){return done[i/32]&(1u<<(i%32));}
static int count(){return __builtin_popcount(done[0])+__builtin_popcount(done[1]&7);}
static bool is(int kind){return current>=0&&rampages[current].kind==kind;}
}
static int rideId(int model){return model<cars?-1:fleet[model-cars].index;}
static int catalogId(int model){return model<cars?model:fixedCars+rideId(model);}
static int rideKind(int model){
    int id=rideId(model);
    if(id==94||id==95)return 0;
    return id<71?0:id<77?1:id<87?2:3;
}
static int carCamera,zoom;
static float orbit,orbitC=1,orbitS;
static void orbitCamera(unsigned keys,float dt){
    float step=clamp(dt,0.f,.15f);
    int direction=!!(keys&LookRight)-!!(keys&LookLeft);
    if(zoom||body.death||(driver>=0&&carCamera==2))orbit=0;
    else if(direction)orbit=remainderf(orbit+direction*2.35f*step,6.2831853f);
    else orbit-=clamp(orbit,-5.f*step,5.f*step);
    orbitC=cosf(orbit);orbitS=sinf(orbit);
}
static float viewYaw(){
    return yaw+orbit+(driver>=0&&!zoom&&carCamera!=2?box.cameraLag:0);
}
static float chaseBack(){
    if(zoom)return .2f;
    if(driver<0)return body.death?5.8f:4.35f;
    if(carCamera==2)return .75f;
    int model=actors[driver].model,id=rideId(model);
    return (id==100?46:id>=95&&id<=98?5:rideKind(model)>=2?16:9.2f+box.extension)*(carCamera==1?1.45f:1.f);
}
static float chaseHeight(){
    if(zoom)return 1.32f+jumpHeight;
    return driver<0?(body.death?2.32f:1.95f+jumpHeight):carCamera==2?1.55f:chaseBack()*.225f+.95f;
}
static bool vehicleData(int id,void* dest,int size,int offset){
    if(unsigned(id)>=102)return false;
    if(id<71)return bulkRead(garageFile,dest,size,512+8192*id+offset);
    bool special=id>=94;
    auto fp=openData(special?"special.bin":"extra.bin");if(!fp)return false;
    uint32 head[2];
    bool ok=bulkRead(fp,head,8,0)&&!memcmp(head,"VCG1",4)&&head[1]==(special?8:23)&&
        bulkRead(fp,dest,size,512+8192*(id-(special?94:71))+offset);
    fclose(fp);return ok;
}
static float gameSpeed=1,bodyScale=1;
static int wanted;
static bool firstKill;
static float chaseTime;
static void crime(int amount){
    firstKill=false;
    wanted=min(6,wanted+amount);chaseTime=20+5*wanted;
}
static void clearWanted(){wanted=0;firstKill=false;}
// Count victims, not attacks or damage ticks. Scripted wanted levels are separate.
static void streetKill(bool police=false){
    if(Ramp::current>=0)return;
    if(!wanted&&!firstKill){firstKill=true;return;}
    crime(wanted&&police?2:1);
}
static const WheelSet& rig(int model){return model<cars?wheelSets[model]:fleet[model-cars].wheels;}
static const Handling& spec(int model){return model<cars?handling[model]:fleet[model-cars].h;}
static bool getModel(int slot,int id){
    VehicleRecord m{};
    if(!vehicleData(id,&m,172,0)||
       !m.count||m.count*32+m.materials*64>7680||!memchr(m.name,0,12)||
       unsigned(m.wheels.model)>=4||!(m.wheels.scale>.1f&&m.wheels.scale<4)||
       m.h.gears<1||m.h.gears>6||!(m.h.mass>0&&m.h.inertia>0&&m.h.maxSpeed>0&&m.h.maxSpeed<150))return false;
    m.index=id;fleet[slot]=m;return true;
}
static Actor thrown[2];
struct Drop{float x,y,z,ttl;int amount;};
static Drop drops[12];
static int ejectIndex,dropIndex,streetMoney;
static void knockDown(Actor& a,float angle,float impulse,bool loot){
    if(a.down>0)return;
    a.down=4.f;a.vx=impulse*sinf(angle);a.vy=impulse*cosf(angle);
    a.angle=angle;a.roll=min(3.2f,impulse*.31f);
    if(loot){
        sequence=1664525u*sequence+1013904223u;
        drops[dropIndex++%12]={a.x,a.y,a.z,30,5+int((sequence>>16)%46)};
    }
}
static void collapse(const Actor& victim){
    auto& p=thrown[ejectIndex++%2];p=victim;
    knockDown(p,yaw,2.4f,false);
}
static void eject(Actor& car,float angle,float force,bool crash){
    if(car.parked)return;
    Actor& a=thrown[ejectIndex++%2];a={};
    a.active=true;a.model=car.model&1;a.angle=car.angle;
    a.x=car.x-1.1f*cosf(car.angle);a.y=car.y+1.1f*sinf(car.angle);a.z=car.z;
    car.parked=true;car.speed=0;
    knockDown(a,angle,force,crash);
    a.recover=!crash;
}
static bool fallen(Actor& a,float dt){
    if(a.down<=0)return false;
    a.down-=dt;
    if(a.down<=0){a.down=0;a.active=a.recover;return true;}
    float k=min(dt,.2f);
    float x=a.x+a.vx*k,y=a.y+a.vy*k;
    int h=elevation(x,y);
    if(h!=noFloor&&fabsf(h/32.f-a.z)<1){a.x=x;a.y=y;a.z=h/32.f;}
    float drag=max(0.f,1-k*(a.down>3.6f?2.1f:5.f));
    a.vx*=drag;a.vy*=drag;
    return true;
}
static int nextNode(int node,int prev){
    int best=-1;
    float score=-10;
    auto a=nodes[node];
    for(int e=firstEdge(node);e<firstEdge(node+1);e++){
        int j=links[e];
        auto b=nodes[j];
        if(closed(j)||b.z<20||(node<carNodes)!=(j<carNodes))continue;
        float x=b.x-a.x,y=b.y-a.y,len=sqrtf(x*x+y*y);
        if(len<1)continue;
        float value=j==prev?-5.f:0.f;
        if(prev>=0){
            float dx=a.x-nodes[prev].x,dy=a.y-nodes[prev].y;
            value+=(dx*x+dy*y)/(len*max(1.f,sqrtf(dx*dx+dy*dy)));
        }
        sequence=1664525u*sequence+1013904223u;
        value+=(sequence>>24)*.004f;
        if(value>score){best=j;score=value;}
    }
    return best;
}
#include "life.inc"
static void parkingSpot(){
    constexpr int k=cars-1;
    auto& a=actors[k];
    if(driver==k||(a.active&&(a.parked||a.clock>0||a.stun>0||distance2(a,px,py)<20*20)))return;
    const Parking* select=nullptr;
    float best=55*55;
    for(auto& p:parking){
        if(p.locked&&stage<85)continue;
        float d=sq(p.x*.25f-px)+sq(p.y*.25f-py);
        if(d>best||d<9)continue;
        bool near=false;
        for(int j=0;j<cars-1;j++)if(actors[j].active&&distance2(actors[j],p.x*.25f,p.y*.25f)<16)near=true;
        if(!near){select=&p;best=d;}
    }
    if(!select)return;
    auto& p=*select;
    int model=p.model==255?int(sequence%4):p.model;
    if(model>=fixedCars){
        if(!getModel(k,model-fixedCars))return;
        model=cars+k;
    }
    a={};a.active=a.parked=true;a.model=model;
    a.x=p.x*.25f;a.y=p.y*.25f;a.z=p.z*.25f;a.angle=p.heading*.0245436926f;
}
static void trafficModel(Actor& a,int k){
    // Keep some resident meshes in the mix to bound SD traffic. Bikes use
    // the same graph as cars; boats and aircraft have no road spawn here.
    unsigned pick=sequence>>12;
    constexpr uint8_t city[]={11,12,13,16,19,21,26,28,29,38,39,48,51,54,57,62,63,66,69};
    constexpr uint8_t beach[]={14,23,33,42,52,55,56,60,66};
    constexpr uint8_t heavy[]={15,22,34,37,44,45,67,68};
    int id=-1;
    if(k==2||k==7)id=71+pick%6;
    else if(k==4)id=pick&1?11:38;
    else if(k==8)id=heavy[pick%ARRAY_SIZE(heavy)];
    else if(k==5||k==9)id=px>0?beach[pick%ARRAY_SIZE(beach)]:city[pick%ARRAY_SIZE(city)];
    else if(k==cars-1||k==1)id=city[pick%ARRAY_SIZE(city)];
    if(id>=0&&getModel(k,id))a.model=cars+k;
    constexpr uint16 colors[]={0x43f9,0xcac8,0xdec7,0xbdf7,0x2aef,0xfacc,0x4209,0x8514};
    if(id!=11&&id!=38&&id!=34)a.paint=colors[(pick+k)%ARRAY_SIZE(colors)];
}
static void populate(bool first){
    if(!first)parkingSpot();
    static int scan[2];
    // Scan each part of the graph once, retaining a small set of nearby spawn nodes.
    for(int group=0;group<2;group++){
        int lo=group?cars:0,hi=group?int(ARRAY_SIZE(actors))-(wanted>0):cars;
        int ids[pedSlots],count=0;
        float costs[pedSlots];
        int need=0;
        for(int k=lo;k<hi;k++)need+=!actors[k].active;
        if(!need)continue;
        int begin=group?carNodes:0,total=(group?nodeCount:carNodes)-begin;
        int scanCount=first?total:min(total,384);
        for(int step=0;step<scanCount;step++){
            int i=begin+(scan[group]+step)%total;
            auto n=nodes[i];
            float x=n.x/8.f,y=n.y/8.f;
            if(fabsf(x-px)>80||fabsf(y-py)>80||closed(i)||n.z<20||fabsf(n.z/8.f-foot)>9)continue;
            float d=sq(x-px)+sq(y-py);
            if(d>(80*80)||d<(first?12:19*19)||(count==need&&d>=costs[count-1]))continue;
            bool near=false;
            for(int j=lo;j<hi;j++)if(actors[j].active&&distance2(actors[j],x,y)<(group?6:64))near=true;
            if(near||nextNode(i,-1)<0)continue;
            int j=min(count,need-1);
            while(j&&costs[j-1]>d){ids[j]=ids[j-1];costs[j]=costs[j-1];--j;}
            ids[j]=i;costs[j]=d;count=min(need,count+1);
        }
        scan[group]=(scan[group]+scanCount)%total;
        int p=0;
        for(int k=lo;k<hi&&p<count;k++){
            auto& a=actors[k];if(a.active)continue;
            int i=ids[p++],j=nextNode(i,-1);
            if(j<0)continue;
            // Use the opposite lane of a nearby link for oncoming traffic.
            bool oncoming=!group&&first&&(k==3||k==5||k==7)&&actors[k-1].active&&!actors[k-1].parked;
            if(oncoming){
                auto& lead=actors[k-1];
                i=lead.to;j=lead.from;
                --p;
            }
            auto n=nodes[i];auto b=nodes[j];
            a={};a.active=true;a.from=i;a.to=j;a.model=group?(k-cars)%2:k%4;
            if(group&&fullCrowd&&(!first||k>cars+1)){
                float x=n.x/8.f,y=n.y/8.f;
                unsigned pick=(sequence>>8)+k;
                if(x>350&&y<700){
                    constexpr int beach[]={Ped::hfybe,Ped::hfobe,Ped::hmybe,Ped::hmobe,Ped::bfybe,Ped::bmybe,Ped::bfobe,Ped::bmobe,
                        Ped::wfybe,Ped::wmybe,Ped::wfobe,Ped::wmobe,Ped::wfylg,Ped::wmylg,Ped::wfyjg,Ped::wmyjg};
                    a.model=beach[pick%ARRAY_SIZE(beach)];
                }else if(x<-750&&y<-200&&pick%5==1)a.model=Ped::cba+pick%2;
                else if(x<-700&&y>500&&pick%5==1)a.model=Ped::bka+pick%2;
                else a.model=Ped::male01+pick%(Ped::jmoto-Ped::male01+1);
            }
            a.angle=atan2f(float(b.x-n.x),float(b.y-n.y));
            a.parked=first&&k==0;
            if(!group&&!a.parked)trafficModel(a,k);
            if(a.parked&&cosf(a.angle)<0)a.angle+=3.14159265f;
            float lane=group||a.parked?0.f:1.75f;
            a.x=n.x/8.f+cosf(a.angle)*lane;a.y=n.y/8.f-sinf(a.angle)*lane;a.z=n.z/8.f;
            if(!group&&!a.parked){
                if(oncoming){
                    a.x+=(b.x-n.x)*.0625f;a.y+=(b.y-n.y)*.0625f;a.z+=(b.z-n.z)*.0625f;
                }
                for(int l=0;l<cars;l++){
                    auto& other=actors[l];
                    if(l==k||!other.active||fabsf(a.z-other.z)>2)continue;
                    float u=a.x-other.x,v=a.y-other.y;
                    if(fabsf(u*cosf(a.angle)-v*sinf(a.angle))<2.6f&&
                       fabsf(u*sinf(a.angle)+v*cosf(a.angle))<.5f*(spec(a.model).length+spec(other.model).length)+.5f)
                        a.active=false;
                }
                if(distance2(a,px,py)<25)a.active=false;
            }
            a.speed=group?1.15f+.09f*(k%4):6.5f+.8f*(k%3);
            if(group){
                if(a.model>=Ped::wfyjg&&a.model<=Ped::wmysk)a.speed=2.35f;
                else if(Life::statsFor(a.model).flags&16)a.speed=.92f;
                a.anim=Life::Walk;a.step=float((k+i)&7);
                a.rest=.4f*(k%5);a.steer=(k&1)?1:-1;
                if(cellFor(a.x,a.y)==currentCell){
                    int h=elevation(a.x,a.y);
                    if(h!=noFloor&&fabsf(h/32.f-a.z)<1.5f)a.z=h/32.f;
                }
            }
        }
        // Pair nearby walkers on a pavement even on sparsely sampled links.
        if(group&&first&&Life::enabled&&weather!=2){
            int j=cars+pedSlots-2;
            auto& a=actors[cars];auto& b=actors[j];
            if(a.active&&b.active&&distance2(a,px,py)<22*22&&distance2(b,px,py)>24*24){
                float x=a.x+1.48f*sinf(a.angle),y=a.y+1.48f*cosf(a.angle),z=a.z;
                if(Life::canWalk(x,y,a.z,z)&&Life::clearCars(x,y,z)){
                    b.x=x;b.y=y;b.z=z;b.from=a.from;b.to=a.to;
                    b.angle=a.angle+3.14159265f;
                    Life::chat(a,cars,b,j);
                }
            }
        }
    }
}
static void updateActors(float dt){
    signalClock+=dt;if(signalClock>=16)signalClock-=16;
    for(auto& a:thrown)if(a.active){
        if(!a.recover){fallen(a,dt);continue;}
        if(a.down>0){
            fallen(a,dt);
            if(a.down<=2.4f){
                a.down=0;a.active=true;a.vx=px;a.vy=py;
                Life::state(a,Life::Recover,1.18f);Life::play(a,Life::Rise);
            }
        }else{
            Life::tick(a,dt);
            if((a.timer-=dt)<=0){
                if(a.state==Life::Recover)Life::state(a,Life::Flee,5);
                else a.active=false;
            }
            if(a.active&&a.state==Life::Flee)Life::step(a,atan2f(a.x-a.vx,a.y-a.vy),dt*3.4f,a.z,Life::Run,dt);
        }
    }
    for(int k=0;k<int(ARRAY_SIZE(actors));k++){
        auto& a=actors[k];
        if(!a.active||k==driver)continue;
        if(k<cars){
            a.clock=max(0.f,a.clock-dt);
            if(a.wreck){
                a.timer-=dt;
                if(a.timer<=0&&distance2(a,px,py)>35*35)a.active=false;
                continue;
            }
        }
        if(fallen(a,dt)){
            if(a.recover&&a.down<=2.4f){
                a.down=0;a.recover=false;a.stun=1.1f;a.vx=px;a.vy=py;
                Life::state(a,Life::Flee,5);Life::play(a,Life::Rise,1.1f);
            }
            continue;
        }
        if(k>=cars)Life::tick(a,dt);
        if(a.stun>0){
            // Cars slide and turn under the collision impulse before AI takes over.
            if(k<cars){
                float x=a.x+dt*a.vx,y=a.y+dt*a.vy;
                int h=elevation(x,y);
                if(h!=noFloor&&fabsf(h/32.f-a.z)<.65f){
                    a.x=x;a.y=y;a.z=h/32.f;
                    a.angle+=dt*a.step;
                    a.roll+=dt*(a.vx*sinf(a.angle)+a.vy*cosf(a.angle))*2.8f;
                }else{a.vx*=-.12f;a.vy*=-.12f;}
                float sn=sinf(a.angle),cs=cosf(a.angle);
                float along=a.vx*sn+a.vy*cs,lateral=a.vx*cs-a.vy*sn;
                along*=max(0.f,1-(a.parked?3.5f:1.55f)*dt);
                lateral*=max(0.f,1-(weather==2?2.6f:4.7f)*dt);
                a.vx=along*sn+lateral*cs;a.vy=along*cs-lateral*sn;
                a.step*=max(0.f,1-3.5f*dt);
                if(!a.parked)a.speed=clamp(along,0.f,13.f);
            }
            a.stun=max(0.f,a.stun-dt);continue;
        }
        if(distance2(a,px,py)>95*95&&!(k==0&&reservedCar)){a.active=false;continue;}
        if(a.parked)continue;
        // Moving actors spend many frames on one link. Cache its endpoints
        // so unrelated roads sharing a graph page slot don't evict each other.
        struct Segment{uint16 from,to;PathNode n,b;bool junction;};
        static Segment routes[ARRAY_SIZE(actors)];
        auto& link=routes[k];
        if(link.from!=a.from+1||link.to!=a.to+1){
            link.from=a.from+1;link.to=a.to+1;
            link.n=nodes[a.from];link.b=nodes[a.to];
            link.junction=k<cars&&degree(a.to)>=3;
        }
        auto n=link.n,b=link.b;
        float dx=(b.x-n.x)/8.f,dy=(b.y-n.y)/8.f;
        float lane=0,corner=0;
        if(k<cars){
            float inv=1.f/max(.125f,sqrtf(dx*dx+dy*dy)),offset=1.75f;
            // Move the waypoint, not the car. Approach an obstruction at
            // the next node on a wider line and merge back on the next link.
            auto pass=[&](float x,float y,float z,float width){
                float u=x-b.x/8.f,v=y-b.y/8.f;
                if(fabsf(z-b.z/8.f)>1.5f||u*u+v*v>49)return;
                float side=(u*dy-v*dx)*inv;
                if(side<2.8f)offset=max(offset,side+width+.5f*spec(a.model).width+.42f);
            };
            if(driver<0)pass(px,py,foot,.5f);
            for(int j=0;j<cars;j++){
                auto& obstacle=actors[j];
                if(obstacle.active&&obstacle.parked&&(j!=driver||fabsf(speed)<.5f))
                    pass(obstacle.x,obstacle.y,obstacle.z,.5f*spec(obstacle.model).width);
            }
            offset=min(offset,3.8f);
            if(offset>1.75f){
                float u=b.x/8.f+dy*offset*inv,v=b.y/8.f-dx*offset*inv;
                if(cellFor(u,v)==currentCell){
                    int h=elevation(u,v);
                    if(h==noFloor||fabsf(h/32.f-b.z/8.f)>.4f)offset=1.75f;
                }
            }
            lane=offset*inv;
            // After a turn the old lateral offset belongs to the previous
            // street. Acquire the new lane over the first few metres.
            float along=((a.x-n.x/8.f)*dx+(a.y-n.y/8.f)*dy)*inv;
            if(along<5)corner=max(0.f,1-(along+3.5f)*inv);
        }
        float x=b.x/8.f+dy*lane-a.x-dx*corner,y=b.y/8.f-dx*lane-a.y-dy*corner;
        float len=sqrtf(x*x+y*y);
        if(k>=cars){
            if(!Life::pedestrian(a,k,x,y,len,b.z/8.f,dt))continue;
            int next=nextNode(a.to,a.from);
            if(next<0){swap(a.from,a.to);continue;}
            a.from=a.to;a.to=next;
            continue;
        }
        if(len>.001f){
            float gap=100;
            // Hold the front bumper outside the intersection, including
            // long buses. A car already crossing must be able to clear it.
            if(!greenLight&&!madTraffic&&link.junction&&((fabsf(dx)>fabsf(dy))==(signalClock<8))){
                float stopLine=3.1f+.5f*spec(a.model).length;
                float remaining=len+corner*sqrtf(dx*dx+dy*dy);
                if(remaining>stopLine-.5f)gap=remaining-stopLine;
            }
            auto ahead=[&](float u,float v,float size,float radius){
                u-=a.x;v-=a.y;
                float along=(u*x+v*y)/len;
                if(along>0&&fabsf(u*y-v*x)<radius*len)gap=min(gap,along-size);
            };
            auto& handling=spec(a.model);
            float halfWidth=handling.width*.5f+.18f;
            if(driver<0&&fabsf(foot-a.z)<2)ahead(px,py,3.2f,halfWidth+.45f);
            for(int i=0;i<cars;i++)if(i!=k&&actors[i].active&&fabsf(a.z-actors[i].z)<2){
                auto& other=actors[i];
                float clearance=.5f*(handling.length+spec(other.model).length)+.65f;
                ahead(other.x,other.y,clearance,halfWidth+spec(other.model).width*.5f);
                if(other.parked||other.speed<.5f||distance2(other,a.x,a.y)>400)continue;
                // Yield to a crossing vehicle that will reach our lane first.
                float vx=sinf(other.angle),vy=cosf(other.angle);
                float cross=(vx*y-vy*x)/len;
                if(fabsf(cross)<.45f)continue;
                float u=other.x-a.x,v=other.y-a.y;
                float side=(u*y-v*x)/len;
                float t=-side/(cross*other.speed);
                if(t<=0||t>1.8f)continue;
                float at=(u*x+v*y+t*other.speed*(vx*x+vy*y))/len;
                if(at>0&&at<max(a.speed,2.f)*(t+1.3f)&&
                   at>=a.speed*(t+(i<k?-.2f:.2f)))gap=min(gap,at-clearance);
            }
            float roadGap=gap;
            if(!madTraffic)for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
                auto& p=actors[i];
                if(!p.active||p.down||fabsf(a.z-p.z)>1.65f||distance2(p,a.x,a.y)>225)continue;
                float lead=p.parked?0.f:p.anim==Life::Walk?.42f*p.speed:
                           p.anim==Life::Run?1.35f:p.anim==Life::Sprint?1.95f:0.f;
                ahead(p.x,p.y,2.6f,halfWidth+.5f);
                if(lead)ahead(p.x+lead*sinf(p.angle),p.y+lead*cosf(p.angle),2.6f,halfWidth+.5f);
            }
            // A driver waiting for a pedestrian also warns them. Keep the
            // cooldown local to that car and leave mission audio alone.
            a.rest=max(0.f,a.rest-dt);
            if(gap<roadGap&&gap<1.6f&&a.speed<1.5f){
                a.timer+=dt;
                if(a.timer>1.3f&&!a.rest){
                    a.rest=6;a.timer=0;
                    if(!pendingEffect&&distance2(a,px,py)<14*14)effect(1);
                }
            }else a.timer=0;
            float cruise=clamp(handling.maxSpeed*.19f,6.f,12.f)*(madTraffic?2.3f:1.f);
            float stopping=clamp(handling.brake*.72f,3.8f,8.f)*(weather==2?.75f:1.f);
            float reaction=gap<roadGap?.38f:.18f;
            float target=min(cruise,sqrtf(max(0.f,gap-reaction*a.speed)*1.6f*stopping));
            a.action=target<a.speed-.3f||gap<=0?.35f:max(0.f,a.action-dt);
            a.speed+=clamp(target-a.speed,-stopping*dt,clamp(handling.engine*.36f,1.3f,4.6f)*dt);
            if(gap<=0)a.speed=0;
            // Recycle a jammed, unseen ambient vehicle after a complete
            // signal cycle. Never remove a vehicle in the player's view.
            a.turn=a.speed<.25f?a.turn+dt:0;
            if(a.turn>16&&distance2(a,px,py)>35*35&&!(k==0&&reservedCar)&&
               (a.x-px)*sinf(viewYaw())+(a.y-py)*cosf(viewYaw())<-15){
                a.active=false;continue;
            }
        }
        float dist=min(len,dt*a.speed);
        if(len>.001f){
            float nx=a.x+x*dist/len,ny=a.y+y*dist/len;
            if(dist==0)continue;
            a.roll=remainderf(a.roll+2*dist/rig(a.model).scale,6.2831853f);
            float dir=atan2f(x,y);
            a.steer=clamp(remainderf(dir-a.angle,6.2831853f),-.45f,.45f);
            Life::turnTo(a,dir,dt,3.8f);a.x=nx;a.y=ny;a.z+=(b.z/8.f-a.z)*dist/len;
        }
        if(!corner&&len<=dist+.001f){
            int next=nextNode(a.to,a.from);
            if(next<0){a.speed=0;swap(a.from,a.to);continue;}
            a.from=a.to;a.to=next;
        }
    }
    spawnTimer-=dt;
    if(spawnTimer<=0){populate(false);spawnTimer=1.f;}
    if(passenger.active){
        Life::tick(passenger,dt);
        if(driver<0)aboard=false;
        float d=sqrtf(distance2(passenger,px,py));
        if(driver>=0&&d<=3.8f)aboard=true;
        if(aboard){passenger.x=px;passenger.y=py;passenger.z=foot;}
        else if(d>1.3f){
            float step=min(dt*3.4f,d-1.3f);
            passenger.angle=atan2f(px-passenger.x,py-passenger.y);
            passenger.x+=step*sinf(passenger.angle);passenger.y+=step*cosf(passenger.angle);
            passenger.z+=(foot-passenger.z)*step/d;
            Life::move(passenger,Life::Run,step);
        }else Life::play(passenger,Life::Idle);
    }
}
static bool moveTo(float x,float y){
    int h=elevation(x,y);
    if(h==noFloor||fabsf(h/32.f-foot)>.51f)return false;
    if(!loadCell(cellFor(x,y)))return false;
    px=x;py=y;foot=h/32.f;return true;
}
static int nearbyCar(){
    int id=-1;float best=25;
    for(int i=0;i<cars;i++){
        auto& a=actors[i];float d=distance2(a,px,py);
        if(a.active&&!a.wreck&&fabsf(a.z-foot)<(rideKind(a.model)==2?6.f:1.6f)&&d<best){id=i;best=d;}
    }
    return id;
}
static void useCar(){
    if(taxiLift>0)return;
    if(driver<0){
        int i=nearbyCar();if(i<0)return;
        braking=siren=false;
        auto& a=actors[i];
        if(rideKind(a.model)==2||rideKind(a.model)==3){
            if(!loadCell(cellFor(a.x,a.y)))return;
            px=a.x;py=a.y;foot=a.z;
        }else if(!moveTo(a.x,a.y))return;
        float initial=a.stun>0?a.vx*sinf(a.angle)+a.vy*cosf(a.angle):a.parked?0:a.speed;
        a.vx=a.vy=a.step=a.stun=a.timer=a.rest=a.action=a.clock=0;
        eject(a,a.angle-1.5708f,3,false);
        driver=i;speed=initial;yaw=a.angle;motion=0;phase=0;a.parked=true;body={};
        effect(18);
        box={};box.gear=1;
    }else{
        speed=0;
        effect(17);
        if(rideKind(actors[driver].model)>=2||seaways||flyingCars||heliCars||spiderCar){
            for(int j=0;j<32;j++){
                float dist=1.8f+(j/8)*1.5f,angle=yaw+(j%8)*.785398f;
                float x=px+dist*sinf(angle),y=py+dist*cosf(angle);
                int h=elevation(x,y);
                if(h==noFloor||fabsf(foot-h/32.f)>5||!loadCell(cellFor(x,y)))continue;
                px=x;py=y;foot=h/32.f;driver=-1;break;
            }
            return;
        }
        for(float sign:{-1.f,1.f}){
            if(moveTo(px+sign*1.9f*cosf(yaw),py-sign*1.9f*sinf(yaw))){actors[driver].steer=0;driver=-1;break;}
        }
    }
}
#include "drive.inc"
// A footprint from handling.cfg, projected onto both cars' local axes.
// Resolve along the shallowest penetration, leaving tangential speed intact.
static bool impactCar(Actor& car,Actor& a,float x,float y,float s,float c){
    auto& h=spec(car.model);auto& o=spec(a.model);
    float u=a.x-x,v=a.y-y;
    if(u*u+v*v>sq((h.length+o.length)*.62f)||fabsf(a.z-foot)>1.65f)return false;
    float sn=sinf(a.angle),cs=cosf(a.angle);
    float dot=fabsf(s*sn+c*cs),cross=fabsf(s*cs-c*sn);
    float depth=1e6f,nx=0,ny=0;
    auto axis=[&](float i,float j,float extent){
        float d=i*u+j*v,overlap=extent*.48f-fabsf(d);
        if(overlap<=0)return false;
        if(overlap<depth){depth=overlap;nx=d<0?-i:i;ny=d<0?-j:j;}
        return true;
    };
    if(!axis(c,-s,h.width+o.width*dot+o.length*cross)||
       !axis(s,c,h.length+o.length*dot+o.width*cross)||
       !axis(cs,-sn,o.width+h.width*dot+h.length*cross)||
       !axis(sn,cs,o.length+h.length*dot+h.width*cross))return false;
    // Physics can take many substeps before traffic advances. While touching,
    // continue resolving forces but only charge damage for the first impact.
    bool fresh=a.clock<=0;
    if(!fresh)a.clock=.26f;
    if(nx*(x-px)+ny*(y-py)<=0)return false;
    float forward=nx*s+ny*c,side=nx*c-ny*s;
    float vx=a.stun>0?a.vx:a.parked?0:a.speed*sn,vy=a.stun>0?a.vy:a.parked?0:a.speed*cs;
    float closing=speed*forward+box.slip*side-vx*nx-vy*ny;
    if(closing<=0)return false;
    float impulse=closing*(fresh?1.16f:1.f);
    float push=a.wreck?0:impulse*h.mass/(h.mass+o.mass),recoil=impulse-push;
    float torque=nx*v-ny*u;
    speed-=recoil*forward;box.slip=clamp(box.slip-recoil*side,-12.f,12.f);
    box.spin=clamp(box.spin-torque*recoil*.16f/h.inertia,-1.7f,1.7f);
    if(fresh&&closing>3){
        a.clock=.26f;
        if(closing>7)Life::alarm(x,y,foot,Life::Crash);
        car.hits+=collisionDamage(car.model,max(0.f,recoil-1.6f)*24);
        if(!a.wreck)a.hits+=min(620,collisionDamage(a.model,max(0.f,push-1.6f)*24));
        effect(closing>18?147:137);
        // A body blow sets the suspension moving even if the tyres are locked.
        box.pitchRate+=clamp(recoil*forward*.056f,-.8f,.8f);
        box.rollRate-=clamp(recoil*side*.075f,-1.f,1.f);
    }
    if(a.wreck)return true;
    if(rideKind(a.model)==1&&push>6&&!a.parked)eject(a,atan2f(nx,ny),min(10.f,push),false);
    a.vx=vx+push*nx;a.vy=vy+push*ny;
    a.stun=max(a.stun,clamp(.06f+.046f*push,.09f,.8f));
    a.step=clamp(a.step-torque*push*.16f/o.inertia,-2.5f,2.5f);
    return true;
}
static void drive(unsigned keys,float dt){
    braking=keys&Hand||((keys&Brake)&&speed>=0)||((keys&Gas)&&speed<0);
    if(!taxiLift&&Stunt::advance(keys,dt))return;
    auto& car=actors[driver];auto& h=spec(car.model);
    if(taxiLift>0||((keys&Horn)&&taxiFares>=100&&taxiModel(rideId(car.model))&&fabsf(speed)>3)){
        float u=px+speed*dt*sinf(yaw),v=py+speed*dt*cosf(yaw);
        int floor=elevation(u,v);
        if(floor!=noFloor&&fabsf(foot-floor/32.f)<1.5f&&loadCell(cellFor(u,v))){
            px=car.x=u;py=car.y=v;foot=floor/32.f;
        }
        taxiLift+=dt;
        if(taxiLift>=1.f){taxiLift=0;effect(137);}
        car.z=foot+8.f*taxiLift*(1-taxiLift);
        return;
    }
    int mode=rideKind(car.model);
    bool heli=mode==3||(mode<2&&heliCars);
    bool fly=heli||(mode==2?flyingBoats:flyingCars);
    if(mode>=2||seaways||fly||spiderCar){
        if(mode>=2){
            float target=keys&Hand?0:keys&Gas?h.maxSpeed:keys&Brake?-6:0;
            speed+=clamp(target-speed,-12*dt,dt*(mode==2?6:9));
            yaw+=(int(bool(keys&Right))-int(bool(keys&Left)))*dt*1.35f;
        }else{
            for(int i=0;i<10;i++)dynamics(car,keys,dt*.1f);
        }
        float x=px+speed*dt*sinf(yaw),y=py+speed*dt*cosf(yaw);
        int h0=elevation(x,y);
        float ground=h0==noFloor?6.f:max(6.f,h0/32.f);
        bool wet=sea(x,y)&&(h0==noFloor||h0<=208||underBridge(x,y));
        if(wet)ground=6.f;
        float target=ground;
        if(fly){
            float lift=heli?((keys&Hand)?-9.f:keys&Jump?9.f:keys&Gas?4.f:0.f):fabsf(speed)>10?5.f:-4.f;
            target=clamp(foot+lift*dt,ground,max(ground,90.f));
        }
        bool pass=fly||(mode==2?wet:(wet&&seaways)||(h0!=noFloor&&(spiderCar||fabsf(ground-foot)<1.f)));
        if(pass&&loadCell(cellFor(x,y))){
            px=x;py=y;foot=target;
            car.roll+=dt*speed*2;
        }else speed=0;
        car.x=px;car.y=py;car.z=foot;car.angle=yaw;return;
    }
    int steps=max(1,int(ceilf(dt*max(50.f,fabsf(speed)*3))));
    dt/=steps;
    for(int j=0;j<steps;j++){
        dynamics(car,keys,dt);
        float s=sinf(yaw),c=cosf(yaw);
        float dx=(s*speed+c*box.slip)*dt,dy=(c*speed-s*box.slip)*dt;
        float x=px+dx,y=py+dy;
        bool hit=false;
        for(int i=0;i<cars;i++)if(i!=driver&&actors[i].active&&impactCar(car,actors[i],x,y,s,c)){
            hit=true;break;
        }
        if(hit){
            // Continue with the tangential component of the post-contact velocity.
            float normalX=s*speed+c*box.slip,normalY=c*speed-s*box.slip;
            x=px+normalX*dt;y=py+normalY*dt;
            dx=x-px;dy=y-py;
        }
        if(!moveTo(x,y)){
            // Glancing collisions with a building can still slide along its wall.
            bool alongX=fabsf(dx)>fabsf(dy);
            if((alongX?fabsf(dx):fabsf(dy))>.001f&&moveTo(alongX?x:px,alongX?py:y)){
                float lateral=alongX?dy/dt:dx/dt;
                speed-=lateral*(alongX?c:s);
                box.slip-=lateral*(alongX?-s:c);
                box.spin*=.7f;
                if(fabsf(lateral)>4){car.hits+=collisionDamage(car.model,10*(fabsf(lateral)-4));effect(136);}
                continue;
            }
            if(fabsf(speed)>3){
                car.hits+=collisionDamage(car.model,(fabsf(speed)-3)*15);
                effect(fabsf(speed)>18?147:136);
            }
            box.slip=box.spin=0;speed=fabsf(speed)>5?-.14f*speed:0;break;
        }
        if(fabsf(speed)>3)for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
            auto& p=actors[i];
            if(!p.active||p.down||fabsf(p.z-foot)>1.5f)continue;
            float u=p.x-px,v=p.y-py;
            if(fabsf(u*c-v*s)<h.width*.5f+.18f&&fabsf(u*s+v*c)<h.length*.5f+.1f){
                p.recover=fabsf(speed)<8&&!(p.model==13&&Ramp::is(2));
                knockDown(p,atan2f(dx,dy),min(13.f,fabsf(speed)*.85f),!p.recover);
                Life::alarm(p.x,p.y,p.z,Life::Crash,&p);
                if(Ramp::is(2)&&p.model==13)Ramp::left--;
                else if(!p.recover)streetKill(p.model==15);
                speed*=.93f;
            }
        }
        car.roll=remainderf(car.roll+2*speed*dt/rig(car.model).scale,6.2831853f);
    }
    auto& a=actors[driver];a.x=px;a.y=py;a.z=foot;a.angle=yaw;
}
