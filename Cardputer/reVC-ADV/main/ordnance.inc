// One airborne projectile and one persistent fire/gas patch. The simulation
// uses the street height field and the same actor slots as ordinary shots.
namespace Ordnance {
struct Shot{
    int arm;
    float x,y,z,u,v,w,elapsed,flight;
};
static Shot shot;
static float x,y,z,ttl,pulse;
static int kind;
static bool special(int arm){return (arm>=12&&arm<=15)||arm==29||arm==30;}
static void reset(){shot={};ttl=0;}
static void launch(int arm,const Actor* target){
    float d=arm==30?4.f:arm==29||arm==15?45.f:19.f;
    float u=target?target->x:px+d*sinf(yaw),v=target?target->y:py+d*cosf(yaw);
    int h=target?noFloor:elevation(u,v);
    float w=target?target->z+.4f:h==noFloor?foot:float(h)/32.f;
    bool thrown=arm>=12&&arm<=14;
    float flight=arm==30?.05f:clamp(hypotf(u-px,v-py)/(thrown?19.f:55.f),.05f,1.5f);
    shot={arm,px,py,foot+1.35f,u,v,w,0,flight};
    shotFlash=max(shotFlash,arm==30?.12f:flight);
}
static void position(float& u,float& v,float& w){
    float t=min(1.f,shot.elapsed/shot.flight);
    u=shot.x+t*(shot.u-shot.x);v=shot.y+t*(shot.v-shot.y);
    w=shot.z+t*(shot.w-shot.z);
    if(shot.arm<=14)w+=12*t*(1-t);
}
static bool update(float dt){
    bool fresh=false;
    if(shot.arm){
        shot.elapsed+=dt;
        if(shot.elapsed>=shot.flight+(shot.arm==12?.45f:0.f)){
            kind=shot.arm;position(x,y,z);shot={};
            ttl=kind==13?4.f:kind==14?3.f:kind==30?.65f:.48f;
            pulse=0;fresh=true;
        }
    }
    if(ttl<=0)return true;
    bool gas=kind==13,fire=kind==14||kind==30;
    ttl-=dt;pulse-=dt;
    if(!fresh&&(!(gas||fire)||pulse>0))return true;
    pulse=.38f;
    if(fresh&&!gas&&kind!=30)effect(47);
    if(fresh)Life::alarm(x,y,z,Life::Explosion);
    float radius=kind==30?2.3f:gas||fire?4.7f:7.f;
    for(int i=0;i<int(ARRAY_SIZE(actors));i++){
        auto& a=actors[i];
        if(!a.active||a.down>0||distance2(a,x,y)+sq(a.z-z)>sq(radius))continue;
        if(i<cars){
            if(gas||i==driver||(!i&&reservedCar)||a.hits>=1000)continue;
            a.hits+=fire?240:1000;
            if(a.hits>=1000&&Ramp::is(3))Ramp::left--;
            else if(a.hits>=1000)a.weaponKill=true;
        }else{
            if(gas){a.stun=1.2f;Life::play(a,Life::Cower,1.2f);continue;}
            knockDown(a,atan2f(a.x-x,a.y-y),fire?2.f:7.f,true);
            if(a.model==13&&Ramp::is(0)&&driver<0)Ramp::left--;
            else streetKill(a.model==15);
        }
    }
    if(driver<0&&damageDelay<=0&&sq(px-x)+sq(py-y)+sq(foot-z)<sq(radius*.8f)&&
       !(fire&&(achievements&128))){
        int damage=gas?3:fire?10:48,block=min(armour,damage);
        armour-=block;health-=damage-block;damageDelay=.55f;
        hurt();if(health<=0)return false;
    }
    return true;
}
static void draw(){
    auto place=[](float u,float v,float w,int arm,float extent){
        float s=sinf(viewYaw()),c=cosf(viewYaw()),dx=u-px,dy=v-py;
        float dep=chaseBack()+dx*s+dy*c;
        if(dep<.4f)return;
        float f=157.5f*max(1,zoom)/dep;
        int a=120+int(f*(dx*c-dy*s)),b=51+int(f*(foot+chaseHeight()-w));
        if(a<-60||a>300||b<-60||b>195)return;
        if(!extent){dot(a,b,2,0);dot(a,b,1,arm==29?0xe0ff:0x9bd6);return;}
        int r=clamp(int(extent*f),4,56);
        for(int i=0;i<36;i++){
            int j=(i*17+int(signalClock*35))%37;
            int tx=a+((i*23%37)-18)*r/20,ty=b-j*r/22;
            dot(tx,ty,max(1,r/10),arm==13?0x59ce:j>29?0x1084:i%3?0x00fc:0xe0ff);
        }
    };
    if(shot.arm){float u,v,w;position(u,v,w);place(u,v,w,shot.arm,0);}
    if(ttl>0)place(x,y,z,kind,kind==30?1.f:kind==14?1.7f:kind==13?2.f:2.5f*ttl*2);
}
}
