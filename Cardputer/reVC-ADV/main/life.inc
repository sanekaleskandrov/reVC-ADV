// Small, local adaptations of CCivilianPed::ProcessControl, CPed::Avoid,
// SetEvasiveStep and SetChat from Potato. Scripted actors keep their own AI.
namespace Life {
enum Clip:uint8_t {Walk=0,Idle=8,Run=12,Sprint=20,Hit=28,Talk=32,Cower=38,
                   Cross=42,Swing=46,Evade=52,Aim=56,Rise=60};
enum State:uint8_t {Wander,Chat,Watch,Scared,Flee,Dodge,Confront,Recover};
struct Stats{uint8_t flee,turn,fear,temper,law,power,weakness,flags;};
static Stats info[Ped::count];
static_assert(sizeof info==1056);
static bool enabled,horn;
static const Stats& statsFor(int model){
    static constexpr Stats fallback={17,75,45,30,30,32,32,6};
    return enabled&&unsigned(model)<Ped::count?info[model]:fallback;
}
static bool openPack(FILE* f){
    uint32 h[7];
    return bulkRead(f,h,sizeof h,0)&&!memcmp(h,"VCL1",4)&&h[1]==132&&h[2]==64&&h[3]==160&&
        h[4]==34605056&&h[5]==51644416&&bulkRead(f,info,sizeof info,512)&&
        Core::checksum(info,sizeof info)==h[6];
}
static void play(Actor& a,Clip clip,float duration=0){
    if(a.anim!=clip||duration>0)a.clock=0;
    a.anim=clip;
    if(duration>0)a.action=duration;
}
static void tick(Actor& a,float dt){
    a.clock+=dt;if(a.clock>=12)a.clock-=12;
    a.rest=max(0.f,a.rest-dt);
    if(a.action>0){
        a.action=max(0.f,a.action-dt);
        if(!a.action)play(a,Idle);
    }
}
static void move(Actor& a,Clip clip,float dist){
    if(!a.action)play(a,clip);
    a.step=fmodf(a.step+dist*(clip==Walk?5.6f:clip==Run?3.5f:3.1f),8.f);
}
static int frame(const Actor& a){
    int step=int(a.step)&7;
    switch(a.anim){
    case Walk:case Run:case Sprint:return a.anim+step;
    case Idle:return Idle+(int(a.clock*1.6f)&3);
    case Hit:return Hit+min(3,int(a.clock*8));
    case Talk:return Talk+int(a.clock*1.5f)%6;
    case Cower:return Cower+min(3,int(a.clock*7));
    case Cross:return Cross+(int(a.clock*3)&3);
    case Swing:return Swing+min(5,int(a.clock*9));
    case Evade:return Evade+min(3,int(a.clock*6));
    case Aim:return Aim+min(3,int(a.clock*6));
    case Rise:return Rise+min(3,int(a.clock*3.4f));
    default:return Idle;
    }
}
static void state(Actor& a,State id,float time){
    a.state=id;a.timer=time;a.partner=0;a.action=0;a.clock=0;a.turn=0;a.roll=0;
}
static void turnTo(Actor& a,float dir,float dt,float rate){
    float diff=remainderf(dir-a.angle,6.2831853f);
    a.angle=remainderf(a.angle+clamp(diff,-dt*rate,dt*rate),6.2831853f);
}
enum Event{Fight,Gun,Explosion,Crash};
static void alarm(float x,float y,float z,Event cause,const Actor* except=nullptr){
    float radius=cause==Gun?30:cause==Explosion?40:cause==Crash?13:9;
    for(int k=cars;k<int(ARRAY_SIZE(actors));k++){
        auto& a=actors[k];
        if(!a.active||a.parked||a.down>0||a.stun>0||&a==except||fabsf(a.z-z)>4)continue;
        float d=distance2(a,x,y);if(d>sq(radius))continue;
        auto& p=statsFor(a.model);
        // Automatic fire must not restart the cower animation every tick.
        if(cause==Gun&&(a.state==Scared||a.state==Flee)&&sq(a.vx-x)+sq(a.vy-y)<9)continue;
        if((cause==Fight||cause==Crash)&&(a.state==Flee||a.state==Confront||a.state==Dodge))continue;
        a.vx=x;a.vy=y;a.rest=8;
        if((cause==Explosion&&d>400)||(cause==Fight&&p.temper>=p.fear&&d>9)){
            state(a,Watch,1.8f);play(a,Cross);
        }else if(cause==Gun&&(p.flags&128)&&d>9&&a.state!=Flee){
            state(a,Scared,.45f+.004f*p.fear);play(a,Cower);
        }else{
            state(a,Flee,cause==Explosion?2.f:cause==Gun&&p.fear>p.law?10.f:5.f);
        }
    }
}
static void struck(Actor& a,bool gun){
    auto& p=statsFor(a.model);
    bool angry=!gun&&p.temper>p.fear&&p.temper>50&&driver<0;
    state(a,angry?Confront:Flee,angry?7.f:5.f);
    a.vx=px;a.vy=py;a.stun=.54f;a.rest=.25f;
    play(a,Hit,.55f);
}
static bool canWalk(float x,float y,float z,float& floor){
    // Outside the current 64 m tile the road link supplies Z. Avoid random
    // single-byte SD reads for every actor on every candidate heading.
    int id=cellFor(x,y);
    if(id!=currentCell)return id>=0;
    int h=elevation(x,y);
    if(h==noFloor||fabsf(h/32.f-z)>.78f||h<185)return false;
    floor=h/32.f;return true;
}
static bool clearCars(float x,float y,float z){
    for(int k=0;k<cars;k++){
        auto& car=actors[k];
        if(!car.active||fabsf(z-car.z)>1.6f||distance2(car,x,y)>49)continue;
        auto& h=spec(car.model);
        float s=sinf(car.angle),c=cosf(car.angle),dx=x-car.x,dy=y-car.y;
        if(fabsf(dx*c-dy*s)<h.width*.48f+.18f&&fabsf(dx*s+dy*c)<h.length*.48f+.15f)return false;
    }
    return true;
}
static bool step(Actor& a,float heading,float dist,float floor,Clip clip,float dt,bool avoid=true){
    if(dt<=0||dist<=0)return false;
    float side=a.steer<0?-1:1;
    for(int i=0;i<5;i++){
        float dir=heading+side*(i==0?0:i==1?.8f:i==2?-.8f:i==3?1.57f:-1.57f);
        float x=a.x+dist*sinf(dir),y=a.y+dist*cosf(dir),z=floor;
        if(!canWalk(x,y,a.z,z)||(avoid&&!clearCars(x,y,z)))continue;
        if(i)a.steer=(i&1)?side:-side;
        turnTo(a,dir,dt,max(2.f,statsFor(a.model).turn*.08726646f)*(clip==Walk?1.f:1.55f));
        a.x=x;a.y=y;a.z=z;move(a,clip,dist);return true;
    }
    if(!a.action)play(a,Idle);
    return false;
}
// A walker approaching a lane checks the time the car and the walker
// would reach the same point. Once in the lane, danger() handles evasion.
static bool waitForGap(Actor& a,float dx,float dy,float len){
    if(len<.5f||a.speed<=0)return false;
    for(int j=0;j<cars;j++){
        auto& car=actors[j];
        if(!car.active||car.wreck||fabsf(a.z-car.z)>1.6f||distance2(car,a.x,a.y)>28*28)continue;
        float speedAlong=j==driver?speed:car.parked?0:car.speed;
        if(fabsf(speedAlong)<2)continue;
        float s=sinf(car.angle),c=cosf(car.angle),u=a.x-car.x,v=a.y-car.y;
        float side=u*c-v*s,across=(dx*c-dy*s)/len;
        float edge=.5f*spec(car.model).width+.42f;
        if(fabsf(side)<=edge||side*across>=0||fabsf(across)<.25f)continue;
        float t=(fabsf(side)-edge)/(a.speed*fabsf(across));
        if(t>1.3f||t*a.speed>len)continue;
        float closing=fabsf(speedAlong)-copysignf(1.f,speedAlong)*a.speed*(dx*s+dy*c)/len;
        float along=(u*s+v*c)*(speedAlong<0?-1:1);
        float half=.5f*spec(car.model).length;
        if(closing<=0||along+half<closing*t||along-half>closing*(t+1.65f))continue;
        a.vx=car.x;a.vy=car.y;
        state(a,Watch,.35f);play(a,Cross);return true;
    }
    return false;
}
static bool danger(Actor& a,int k){
    if(a.state==Dodge||a.state==Recover)return false;
    for(int j=0;j<cars;j++){
        auto& car=actors[j];
        if(!car.active||fabsf(a.z-car.z)>1.6f||distance2(car,a.x,a.y)>225)continue;
        bool warn=j==driver?(horn||siren):!car.parked&&car.rest>5.6f;
        float v=j==driver?speed:car.parked?0:car.speed;
        if(!warn&&fabsf(v)<3.f)continue;
        float s=sinf(car.angle),c=cosf(car.angle),x=a.x-car.x,y=a.y-car.y;
        float along=(x*s+y*c)*(v<0?-1:1),across=x*c-y*s;
        auto& h=spec(car.model);
        if(along<0||along>max(warn?8.f:0.f,h.length*.5f+.85f*fabsf(v))||
           fabsf(across)>h.width*.5f+(warn?1.f:.55f))continue;
        if(warn&&fabsf(v)<.5f&&a.rest>0&&a.state==Watch)continue;
        state(a,Dodge,.68f);a.rest=2;
        float side=(across==0?k&1:across>0)?1.f:-1.f;
        float floor=a.z;
        if(!canWalk(a.x+side*c,a.y-side*s,a.z,floor))side=-side;
        a.roll=car.angle+side*1.5707963f;
        a.vx=car.x;a.vy=car.y;
        play(a,Evade);return true;
    }
    return false;
}
static void chat(Actor& a,int k,Actor& b,int i){
    state(a,Chat,4.2f);state(b,Chat,4.2f);
    a.partner=i;b.partner=k;a.rest=b.rest=20;
    play(a,Talk);play(b,Idle);
}
static void nearby(Actor& a,int k,float heading){
    auto& p=statsFor(a.model);
    float x=a.x+1.25f*sinf(heading),y=a.y+1.25f*cosf(heading);
    bool avoid=driver<0&&fabsf(a.z-foot)<1.5f&&sq(x-px)+sq(y-py)<1;
    for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
        auto& b=actors[i];
        if(k==i||!b.active||b.down>0||fabsf(a.z-b.z)>1.5f)continue;
        float d=distance2(b,a.x,a.y);
        if(d>6)continue;
        if(k<i&&d>1.1f&&d<3.6f&&!a.rest&&!b.rest&&!b.stun&&!b.parked&&b.state==Wander&&
           !wanted&&weather!=2&&((k+i+a.from+b.to)%4==0)){
            chat(a,k,b,i);return;
        }
        if(distance2(b,x,y)<1&&!(p.temper>p.fear&&p.temper>50))avoid=true;
    }
    if(avoid){
        // Pass on the clearer side instead of always turning right into a wall.
        float floor=a.z;
        float u=a.x+cosf(heading)*.8f,v=a.y-sinf(heading)*.8f;
        a.turn=.58f;a.steer=canWalk(u,v,a.z,floor)&&clearCars(u,v,floor)?1:-1;
    }
}
// Return true on reaching the next path node. Reactions never advance the
// wander cursor, so a civilian can rejoin the pavement after a disturbance.
static bool pedestrian(Actor& a,int k,float dx,float dy,float len,float endZ,float dt){
    if(dt<=0)return false;
    auto& p=statsFor(a.model);
    a.timer=max(0.f,a.timer-dt);a.turn=max(0.f,a.turn-dt);
    if(a.state!=Wander&&!a.timer){
        if(a.state==Scared)state(a,Flee,5);
        else if(a.state==Dodge){state(a,Watch,.8f);play(a,Cross);}
        else state(a,Wander,0);
    }
    bool near=distance2(a,px,py)<30*30;
    if(near)danger(a,k);
    float heading=atan2f(dx,dy);
    if(a.state==Wander&&near&&!a.turn){
        if(waitForGap(a,dx,dy,len))return false;
        nearby(a,k,heading);
    }
    if(a.state==Chat){
        auto& b=actors[a.partner];
        if(!b.active||b.down>0||b.state!=Chat||b.partner!=k||distance2(b,a.x,a.y)>9)state(a,Wander,0);
        else{
            turnTo(a,atan2f(b.x-a.x,b.y-a.y),dt,5);
            play(a,((a.timer>2.1f)==(k<a.partner))?Talk:Idle);return false;
        }
    }
    if(a.state==Watch||a.state==Scared||a.state==Recover){
        if(a.state!=Recover)turnTo(a,atan2f(a.vx-a.x,a.vy-a.y),dt,6);
        return false;
    }
    if(a.state==Dodge){
        step(a,a.roll,dt*((p.flags&16)?2.4f:3.8f),a.z,Evade,dt,false);return false;
    }
    if(a.state==Confront){
        if(driver>=0||distance2(a,px,py)>144)state(a,Wander,0);
        else{
            float dir=atan2f(px-a.x,py-a.y),d=sqrtf(distance2(a,px,py));
            if(d>1.38f)step(a,dir,min(d-1.38f,dt*3.1f),a.z,Run,dt);
            else{turnTo(a,dir,dt,7);if(!a.action)play(a,Idle);}
            return false;
        }
    }
    if(a.state==Flee){
        float x=a.x-a.vx,y=a.y-a.vy;
        if(x*x+y*y<sq(max(10.f,float(p.flee)))||a.timer>4.f){
            bool panic=p.fear>p.law||p.fear>=60;
            float dir=atan2f(x,y);
            // Separate fleeing neighbours rather than stacking them on one ray.
            for(int i=cars;i<int(ARRAY_SIZE(actors));i++){
                auto& b=actors[i];
                if(i==k||!b.active||b.down||fabsf(a.z-b.z)>1.4f||distance2(b,a.x,a.y)>1.7f)continue;
                dir+=((a.x-b.x)*y-(a.y-b.y)*x>0?.48f:-.48f);break;
            }
            step(a,dir,dt*(panic?4.7f:3.25f),a.z,panic?Sprint:Run,dt);
            return false;
        }
        state(a,Wander,0);
    }
    if(len<.28f)return true;
    float dist=min(len,a.speed*dt),destX=a.x+dx,destY=a.y+dy;
    if(a.turn>0)heading+=a.steer*.78539816f;
    if(!near){
        a.x+=dx*dist/len;a.y+=dy*dist/len;a.z+=(endZ-a.z)*dist/len;
        a.angle=heading;move(a,Walk,dist);
    }else if(!step(a,heading,dist,a.z+(endZ-a.z)*dist/len,Walk,dt)){
        a.turn=.6f;
        if(a.steer==0)a.steer=1;
        if((a.roll+=dt)>1.2f){swap(a.from,a.to);a.roll=0;}
        return false;
    }
    a.roll=0;
    return distance2(a,destX,destY)<.0784f;
}
}
