// Supplement the existing Handling records with the remaining PC fields.
// The first five slots are fixed. The rest follow garage, extra and special.
namespace RoadGrip {
struct Profile{
    float spring,damping,upper,lower,bias,antiDive,damage,height,maxKmh,accel,comX,submerged,seat,value;
    uint32 flags;
    uint8_t engine,abs,head,tail;
};
static_assert(sizeof(Profile)==64);
static bool enabled;
static int tile=-1;
static uint8_t materials[512];
static float friction[6]={4.5f,3.2f,3.2f,2,3.6f,2.4f};
static void init(){
    auto fp=openData("drive.bin");
    uint32 tag[2];float data[6]={};
    enabled=bulkRead(fp,tag,8,0)&&!memcmp(tag,"VDR1",4)&&tag[1]==107&&bulkRead(fp,data,24);
    if(fp)fclose(fp);
    for(float a:data)if(enabled&&!(a>0&&a<12))enabled=false;
    if(enabled)memcpy(friction,data,24);
}
static bool read(void* out,int n,int off){
    if(!enabled)return false;
    auto fp=openData("drive.bin");
    bool ok=bulkRead(fp,out,n,off);
    if(fp)fclose(fp);
    return ok;
}
static const Profile& profile(int model){
    int id=catalogId(model);
    static int ids[2]={-1,-1};
    static Profile cache[2];
    int k=driver>=0&&actors[driver].model!=model;
    auto& p=cache[k];
    if(ids[k]!=id){
        if(!read(&p,64,512+64*id)||!(p.spring>.1f&&p.spring<10&&p.upper>p.lower&&
           p.upper-p.lower<3&&p.damping>0&&p.damping<6&&p.damage>=0&&p.damage<10&&
           p.bias>=0&&p.bias<=1&&p.antiDive>=0&&p.antiDive<=1&&p.height>0&&p.height<20&&
           p.maxKmh>0&&p.maxKmh<1000&&p.accel>0&&p.accel<200&&p.comX==0))
            p={1.4f,.12f,.28f,-.16f,.5f,.3f,.6f,1.6f,spec(model).maxSpeed*3.6f,spec(model).engine*2.5f};
        ids[k]=id;
    }
    return p;
}
static void load(){
    if(tile==currentCell||currentCell<0)return;
    if(!read(materials,512,7680+512*currentCell))memset(materials,0,512);
    tile=currentCell;
}
static float grip(int material,uint32 flags){
    if(material>=6)material=0;
    float f=friction[material];
    if(material==3&&(flags&0x4000000))f=friction[0];
    constexpr float rain[]={.75f,.6f,1,1.5f,.6f,1};
    return weather==2?f*rain[material]:f;
}
}
static int collisionDamage(int model,float impulse){
    return int(impulse*RoadGrip::profile(model).damage*2000.f/spec(model).mass);
}
// reVC cTransmission and ProcessControlInputs, in seconds and m/s. Ratios
// preserve the original integer division for the last forward gear.
static float wheelDrive(const Handling& h,float pedal,float top,float reverse,float dt){
    int& g=box.gear;
    int old=g;
    float interval=top/h.gears;
    if(speed<-.5f||(pedal<0&&speed<.5f))g=0;
    else if(speed>=.5f||pedal>0)g=max(g,1);
    while(g>0&&g<h.gears&&speed>(g-1+.6667f)*interval)g++;
    while(g>1&&speed<(g-2+.42f)*interval)g--;
    box.shift=g>old&&old?.12f:max(0.f,box.shift-dt);
    float boost=1;
    if(!g)boost=h.boost&2?2:1;
    else if(h.gears>1){
        if(g==1)boost=h.boost&1?2:h.boost&2?1.6f:1;
        if(g==2&&(h.boost&2))boost=1.3f;
    }
    float limit=g?interval*g:reverse;
    float target=limit*(g&&g<h.gears?4.f:1.f);
    if(!pedal||fabsf(speed)>=limit)return 0;
    return pedal*h.engine*boost*(1-fabsf(speed)/target)/(h.drive=='4'?4.f:2.f);
}
// The PC wheel solver uses 1/50 s as the velocity unit. Applying the same
// contact correction as an acceleration keeps shorter collision steps stable.
static void dynamics(Actor& car,unsigned keys,float dt){
    if(dt<=0)return;
    auto& h=spec(car.model);auto& p=RoadGrip::profile(car.model);
    bool bike=rideKind(car.model)==1,rc=rideId(car.model)==95;
    float top=rc?p.maxKmh/3.6f:h.maxSpeed,reverse=rc?top:bike?2.5f:10.f;
    bool hand=keys&Hand;
    int pedal=!!(keys&Gas)-!!(keys&Brake);
    bool brake=pedal*speed<0&&fabsf(speed)>=.5f;
    bool burnout=(keys&Gas)&&(keys&Brake)&&fabsf(speed)<.5f;
    float drive=wheelDrive(h,brake?0:pedal,top,reverse,dt);
    float turn=!!(keys&Right)-!!(keys&Left);
    box.input+=(turn-box.input)*min(1.f,10*dt);
    // Reduce lock progressively above city speeds, keeping full lock for parking.
    float steering=1.f/(1.f+.00095f*sq(speed));
    car.steer=h.lock*box.input*fabsf(box.input)*max(.36f,steering);
    float sn=sinf(car.steer),cs=cosf(car.steer);
    float sy=sinf(yaw),cy=cosf(yaw);
    auto& mounts=rig(car.model).mounts;
    RoadGrip::load();
    float fx=0,fy=0,moment=0,ground=0,grade=0;
    float height=max(.2f,p.height*.45f+h.comZ);
    float travel=p.upper-p.lower;
    int skids=0;
    bool six=mounts[4].x!=0;
    for(int k=0;k<6;k++){
        auto pt=mounts[k];
        if(!pt.x&&!pt.y)continue;
        float x=pt.x,y=pt.y-h.comY;
        bool front=pt.y>0,locked=hand&&!front;
        float share=bike?2.f:six&&!front?.5f:1.f;
        int i=clamp(int(2048+px+cy*pt.x+sy*pt.y)-(currentCell%64)*64,0,63);
        int j=clamp(int(2048+py-sy*pt.x+cy*pt.y)-(currentCell/64)*64,0,63);
        int m=i/2+32*(j/2);
        int group=(RoadGrip::materials[m/2]>>((m&1)*4))&15;
        int floor=heights[j*64+i];
        float dz=(floor-32)*.25f-foot;
        if(!floor||fabsf(dz)>.65f)dz=0;
        // A 25 cm elevation step must not instantly snap the tyre to a new height.
        box.contact[k]+=(clamp(dz,p.lower,p.upper)-box.contact[k])*min(1.f,22*dt);
        dz=box.contact[k];
        ground+=dz*share*.25f;grade+=(front?1:-1)*dz*share*.5f;
        float compression=clamp(dz-box.heave-x*box.bank-y*box.pitch,p.lower,p.upper);
        float spring=p.spring*(front?p.bias:1-p.bias)*2;
        float load=clamp(1+.48f*spring*compression/travel,.48f,1.52f);
        // Spring compression already transfers most of the axle load.
        // Only add the unsprung response, otherwise FWD loses traction twice.
        float transfer=clamp(.24f*box.accel*height/(6.87f*h.length),-.10f,.10f);
        load*=front?1-transfer:1+transfer;
        // Convert surface.dat's rubber coefficient to a fraction of the
        // supported weight. The flat map has no vertical contact solver.
        float limit=RoadGrip::grip(group,p.flags)*h.grip*load*(gripCheat?4:1);
        limit*=2*(front?h.bias:1-h.bias);
        float grip=limit*((box.sliding&(1<<k))?h.loss:1);
        // Contact velocity includes the angular velocity at this wheel mount.
        float s=front?sn:0,c=front?cs:1;
        float u=box.slip+box.spin*y,v=speed-box.spin*x;
        float across=u*c-v*s,along=u*s+v*c;
        bool powered=h.drive=='4'||h.drive==(front?'F':'R');
        float fwd=powered&&!locked?drive:0;
        bool stopped=locked;
        float side=-across*12.5f;
        if(fwd!=0)side=clamp(side,-grip,grip);
        else{
            // Brake deceleration in handling.cfg is per vehicle. Distribute
            // it once over both axles and then over the two contact patches.
            float stop=brake||burnout?h.brake*.5f*(front?h.brakeBias:1-h.brakeBias):
                       pedal?0:bike?337.5f/(h.mass+200):(h.mass<500?112.5f:562.5f)/h.mass;
            fwd=-along*12.5f;
            if(brake&&p.abs&&!locked&&fabsf(along)>2)
                stop=min(stop,sqrtf(max(0.f,sq(.97f*grip)-sq(side))));
            if(!locked&&stop<=grip)fwd=clamp(fwd,-stop,stop);
            else stopped=true;
        }
        float magnitude2=sq(side)+sq(fwd);
        if(magnitude2>sq(grip)){
            float ratio=limit*h.loss/sqrtf(magnitude2);
            fwd*=ratio;side*=ratio;skids|=1<<k;
        }
        // Blend delivered traction during a shift, without resetting the
        // sliding-wheel state (which would incorrectly increase grip).
        if(powered&&!locked&&drive)fwd*=1-3.5f*box.shift;
        float tread=stopped?0:burnout?(powered?12.f:0):along;
        if(fabsf(fwd)<fabsf(drive)&&powered&&!stopped)tread+=drive;
        box.wheel[k]=remainderf(box.wheel[k]+2*dt*tread/rig(car.model).scale,6.2831853f);
        float lateral=side*c+fwd*s,longitudinal=fwd*c-side*s;
        fx+=share*lateral;fy+=share*longitudinal;
        float anti=p.antiDive*(brake||locked?1:powered?.5f:0);
        float tx=lateral-anti*fwd*s,ty=longitudinal-anti*fwd*c;
        float torque=y*tx-x*ty;
        // Effective mass at the contact, including the moment arm about the COM.
        float force2=sq(tx)+sq(ty);
        moment+=share*torque*force2/max(.00001f,force2*(h.inertia+sq(height))+sq(torque));
    }
    box.sliding=skids;
    box.skid=burnout||(skids&&(hand||brake||fabsf(box.slip)>1.5f))?.24f:max(0.f,box.skid-dt);
    float drag=h.drag*(sq(speed)+sq(box.slip));
    float slope=grade/max(1.f,.7f*h.length);
    fy-=speed*drag+clamp(fabsf(speed),0.f,1.f)*slope*20;
    float v=speed+fy*dt,u=box.slip+(fx-drag*box.slip)*dt;
    // At walking speed tyre rotation constrains the turn radius. At higher
    // speeds the contact moments and tyre slip take over completely.
    float spin=box.spin+(moment-.5f*box.spin)*dt;
    float crawl=clamp(1-fabsf(speed)*.2f,0.f,1.f);
    spin+=(speed*sn/(cs*h.length*.7f)-spin)*crawl*dt*14;
    box.spin=clamp(spin,-3.f,3.f);
    float a=box.spin*dt;
    yaw+=a;
    float target=clamp(-.16f*box.spin+.012f*box.slip,-.31f,.31f);
    box.cameraLag+=(target-box.cameraLag)*min(1.f,dt*7);
    box.extension+=(min(2.6f,.078f*fabsf(speed))-box.extension)*min(1.f,dt*4);
    float next=clamp(v*cosf(a)+u*sinf(a),-reverse,top);
    box.slip=u*cosf(a)-v*sinf(a);
    box.accel+=(next-speed-box.accel*dt)*9.f;
    speed=next;
    if(fabsf(speed)<.1f&&fabsf(box.slip)<.12f&&(!pedal||hand)){
        speed=box.slip=box.spin=0;
    }
    // Damped chassis response, limited to the available suspension stroke.
    float stiffness=clamp(80*p.spring/travel,55.f,650.f);
    float damping=min(32.f,5+106*p.damping);
    auto spring=[&](float& x,float& rate,float aim){
        rate+=dt*(stiffness*(aim-x)-damping*rate);
        x+=rate*dt;
    };
    float roll=fx*height*travel/(20*h.width*p.spring);
    float pitch=box.accel*(1-p.antiDive)*height*travel/(20*h.length*p.spring);
    // Motorcycles lean into the bend. The lean follows lateral acceleration
    // and falls away at walking speed, instead of using the car's body roll.
    float bank=bike?clamp(-box.spin*speed*.078f,-.58f,.58f):clamp(roll,-.14f,.14f);
    spring(box.bank,box.rollRate,bank);
    if(bike)box.bank=clamp(box.bank,-.62f,.62f);
    spring(box.pitch,box.pitchRate,clamp(pitch+slope,-.1f,.1f));
    spring(box.heave,box.bounce,clamp(ground,p.lower,p.upper));
}
