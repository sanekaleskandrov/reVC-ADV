// World coordinates in metres, as used by the IPL paths and CREATE_PLAYER.
static float px,py,foot,yaw,phase;
static int motion;
struct RunGesture{
    float window;
    bool running;
    unsigned update(unsigned keys,float dt,bool enabled){
        if(!enabled||(keys&(Brake|Use|Duck|Pause|Map|Reset|DoorKey|Start))){
            *this={};return keys;
        }
        window=max(0.f,window-dt);
        if(!(keys&Gas))running=false;
        else if(keys&WTap){
            running=window>0||(keys&WPair);
            window=.34f;
        }
        return running?keys|RunKey:keys;
    }
};
static RunGesture runGesture;
static FILE *worldFile,*poseFile;
struct PackedVertex{int16 x,y,z,u,v;};
struct PackedFace{uint8_t tile,light;PackedVertex v[3];};
static_assert(sizeof(PackedFace)==32);
static PackedFace batch[64];
struct PlayerFrame{int16 hand[12],points[1294][3];};
alignas(4) static PlayerFrame skinFrame;
static auto& pose=skinFrame.points;
static long poseOffset;
static int lastPose=-1;
static bool betweenPoses;
static bool ready;
namespace Room {static int id=-1;static bool lobby;static void close();}
#include "chunks.inc"
static PackedFace expand(const Core::Triangle& face,const SmallPoint* data){
    PackedFace f{face.tile,face.light,{}};
    int i=0;
    for(int id:{face.a,face.b,face.c}){
        auto p=data[id];f.v[i++]={p.x,p.y,int16(p.z-32),p.u,p.v};
    }
    return f;
}
#include "crowd.inc"
static bool fullCrowd;
#include "traffic.inc"
static Actor cast[4];
static int castCars;
static float punch,shotFlash,reloadTime;
static int outfitId,equipped;
static bool crouched,kicking;
static bool noBed;
static int waterLayers;
static int handWeapon();
static FILE* horizonFile;
static float minutePart;
static int lighting[9];
static uint16 red[32],green[64],blue[32];
static void paletteLight(){
    for(int i=0;i<64;i++){
        green[i]=min(63,i*(lighting[1]+66)/170);
        if(i>=32)continue;
        red[i]=min(31,i*(lighting[0]+66)/170);
        blue[i]=min(31,i*(lighting[2]+118)/190);
    }
}
static void advanceClock(float dt,bool change){
    if(change){
        int h=script.hour;
        script.hour=h>=21||h<5?12:h<12?12:h<18?18:22;
        script.minute=0;minutePart=0;
    }
    minutePart+=clamp(dt,0.f,1.f)*(fastClock?15:1);
    while(minutePart>=1){
        minutePart-=1;
        if(++script.minute>=60){script.minute=0;script.hour=(script.hour+1)%24;}
    }
}
static uint16 sky(int y){
    int t=min(35,y);
    auto channel=[&](int i){return (lighting[i]*(35-t)+lighting[i+3]*t)/35;};
    return (channel(3)>>3)<<11|(channel(4)>>2)<<5|(channel(5)>>3);
}
static uint16 lit(uint16 pixel,int depth){
    uint16 v=pixel>>8|pixel<<8;
    int r=red[v>>11],g=green[v>>5&63],b=blue[v&31];
    int fogStart=weather==3?1000:weather==2?570:390;
    if(depth<fogStart){
        int fog=clamp((fogStart-depth)*315/fogStart,0,245);
        r+=( (lighting[6]>>3)-r)*fog/256;
        g+=( (lighting[7]>>2)-g)*fog/256;
        b+=( (lighting[8]>>3)-b)*fog/256;
    }
    v=(min(31,r)<<11)|(min(63,g)<<5)|min(31,b);
    return v>>8|v<<8;
}
static void resetPosition(bool atSpawn=true){
    runGesture={};body={};box={};
    Room::close();
    zoom=0;
    Stunt::id=-1;
    jumpHeight=jumpSpeed=0;
    px=script.spawn[0];py=script.spawn[1];phase=yaw=speed=0;motion=0;driver=-1;
    fill_n(actors,ARRAY_SIZE(actors),Actor{});sequence=42;spawnTimer=1;
    fill_n(thrown,2,Actor{});ejectIndex=0;fill_n(drops,12,Drop{});
    if(!atSpawn)return;
    if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor){ready=false;error="Spawn cell";return;}
    foot=elevation(px,py)/32.f;
    populate(true);
}
static bool sized(FILE* fp,long size){
#ifdef ESP_PLATFORM
    return fp&&lseek(fileno(fp),0,SEEK_END)==size;
#else
    return fp&&!fseek(fp,0,SEEK_END)&&ftell(fp)==size;
#endif
}
static int roadCount;
static bool packRead(void* dest,int size,int offset){
    if(!roadCount)return false;
    auto fp=openData("motion.bin");
    bool ok=bulkRead(fp,dest,size,offset);
    if(fp)fclose(fp);
    return ok;
}
static void enterStreet(){
    if(!loaded||error||!script.adapted)return;
    RoadGrip::init();
    worldFile=openData("city.bin");poseFile=openData("poses.bin");
    peopleFile=openData("people.bin");
    uint32 head[2],end;
    auto motionData=openData("motion.bin");
    if(sized(motionData,4265984)&&bulkRead(motionData,head,8,0)&&!memcmp(head,"VMP1",4)&&head[1]<=1800)
        roadCount=head[1];
    if(motionData)fclose(motionData);
    if(!seekWorld(0,head,8)||memcmp(head,"VCW4",4)||head[1]!=16392||
       !seekWorld(16388,&end,4)||!sized(worldFile,end)){error="Bad city.bin";return;}
    if(!sized(poseFile,1153*6*64)){error="Bad poses.bin";return;}
    if(!sized(peopleFile,16*64*sizeof scratch.sprite)){error="Bad people.bin";return;}
    auto pedestrians=openData("crowd.bin");
    if(sized(pedestrians,Ped::count*64*sizeof scratch.sprite)){
        fclose(peopleFile);peopleFile=pedestrians;fullCrowd=true;
    }else if(pedestrians)fclose(pedestrians);
    auto life=openData("life.bin");
    if(sized(life,51644416)&&Life::openPack(life)){
        fclose(peopleFile);peopleFile=life;fullCrowd=Life::enabled=true;
    }else if(life)fclose(life);
    auto fp=openData("cars.bin");
    bool ok=sized(fp,nearOffsets[ARRAY_SIZE(wheelSets)]*sizeof(PackedFace));
    if(fp)fclose(fp);
    if(!ok){error="Bad cars.bin";return;}
    horizonFile=openData("horizon.bin");
    if(!bulkRead(horizonFile,head,8,0)||memcmp(head,"LOD1",4)||head[1]!=4104||
        !bulkRead(horizonFile,&end,4,4100)||!sized(horizonFile,end)){
        error="Horizon data";return;
    }
    garageFile=openData("garage.bin");
    uint32 g[2];
    if(garageFile&&(!bulkRead(garageFile,g,8,0)||memcmp(g,"VCG1",4)||g[1]!=71||!sized(garageFile,512+71*8192))){
        fclose(garageFile);garageFile=nullptr;
    }
    // restartStage selects the actual spawn after the saved checkpoint is read.
    ready=true;
}
static void strideTick(int dir,int clip,float dt){
    body.fight=max(0.f,body.fight-dt);
    if(!body.fight)body.combo=0;
    if(clip){
        if(!motion||body.reverse!=(dir<0)){phase=0;body.stride=0;}
        body.reverse=dir<0;
        body.stride+=dt;body.idle=body.stopped=0;
        body.running=clip==2&&!body.reverse?body.running+dt:0;
        body.tired=false;
    }else{
        if(motion){
            body.rightFoot=phase>=8;
            body.stopped=body.running>.45f?.64f:0;
            body.tired=body.running>4;
            body.running=phase=0;
        }
        body.idle+=dt;body.stopped=max(0.f,body.stopped-dt);
        if(body.idle>20)body.idle-=12;
    }
    motion=clip;
}
static void walk(unsigned keys,float dt){
    Life::horn=keys&Horn;
    if(keys&Reset){resetPosition();return;}
    dt=clamp(dt,0.f,.2f);
    if((keys&Use)&&!useHeld&&!jumpHeight&&Stunt::id<0)useCar();
    useHeld=keys&Use;
    if(driver>=0){drive(keys,dt);updateActors(dt);return;}
    body.land=max(0.f,body.land-dt);
    body.hit=max(0.f,body.hit-dt);
    if(jumpHeight>0||jumpSpeed>0){
        jumpHeight=max(0.f,jumpHeight+dt*(jumpSpeed-5*dt));
        if(!jumpHeight&&jumpSpeed<0){body.land=.3f;effect(43);}
        jumpSpeed=jumpHeight>0?jumpSpeed-10*dt:0;
    }
    yaw+=((keys&Right?1:0)-(keys&Left?1:0))*dt*(zoom?.65f/zoom:1.9f);
    int dir=(keys&Gas?1:0)-(keys&Brake?1:0);
    bool wading=foot<6.f&&sea(px,py)&&jumpHeight==0;
    int clip=dir?((keys&(Hand|RunKey))&&!crouched&&!wading?2:1):0;
    float oldx=px,oldy=py;
    for(int i=0;i<6;i++){
        body.accelerate(dir,clip,crouched,wading,dt/6);
        for(int j=0;j<2;j++){
            float& velocity=j?body.vy:body.vx;
            float x=px+(j?0:velocity*dt/6),y=py+(j?velocity*dt/6:0);
            if((x==px&&y==py)||moveTo(x,y))continue;
            if(jumpHeight>.1f){
                int h=elevation(x,y);
                float rise=h/32.f-foot;
                if(h!=noFloor&&rise<=jumpHeight&&rise>0&&loadCell(cellFor(x,y))){
                    px=x;py=y;foot+=rise;jumpHeight-=rise;continue;
                }
            }
            velocity=0;
        }
    }
    if(oldx==px&&oldy==py)clip=0;
    strideTick(dir,clip,dt);
    phase+=clip?sqrtf(sq(px-oldx)+sq(py-oldy))*(clip==1?6.73f:5.f)*(dir<0&&!Life::enabled?-1:1):dt*6.4f;
    if(phase<0)phase+=16;
    if(phase>=16)phase-=16;
    updateActors(dt);
}
struct RV{float x,y,z,u,v;};
// Only for finite, non-zero rasterizer inputs. Refine the S3 hardware estimate
// twice so long edges and wrapped UVs keep their precision.
static inline __attribute__((always_inline)) float invRaster(float x){
#ifdef __XTENSA__
    float r;
    asm("recip0.s %0, %1":"=f"(r):"f"(x));
    r=r*(2.f-x*r);
    return r*(2.f-x*r);
#else
    return 1.f/x;
#endif
}
static inline __attribute__((always_inline)) RV project(RV a){
    float iz=invRaster(a.z);
    float f=zoom?105.f*zoom:105.f;
    return {80+f*a.x*iz,34-f*a.y*iz,iz,a.u*iz,a.v*iz};
}
static bool distant;
#ifdef VC_RAM
// Only holes left by the near pass can show distant buildings.
static uint8_t openLeft[90],openRight[90];
#endif
static bool scenery;
static int localPaint;
static float cameraClip;
// The first 60 LCD rows hold the contiguous 160 x 90 world image.
static auto worldPixels=reinterpret_cast<uint16 (*)[160]>(screen);
#ifdef ESP_PLATFORM
#define RASTER __attribute__((optimize("O3","no-math-errno"),noclone))
#else
#define RASTER
#endif
RASTER static void surfaceTri(RV a,RV b,RV c,const uint8_t* tile,int light,int tint,int size){
    float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
    if(fabsf(det)<.3f)return;
    int ax=int(a.x),bx=int(b.x),cx=int(c.x),ay=int(a.y),by=int(b.y),cy=int(c.y);
    int x0=max(0,min(ax,min(bx,cx))),x1=min(159,max(ax,max(bx,cx)));
    int y0=max(0,min(ay,min(by,cy))),y1=min(89,max(ay,max(by,cy)));
    if(x1<x0||y1<y0)return;
    float inv=invRaster(det),du=(c.y-a.y)*inv,dv=(a.y-b.y)*inv;
    // The top bit only gives local geometry priority over the skyline.
    // Local triangles must still depth-test against one another and the sea.
    const unsigned depthMask=distant?0xffff:0x7fff,layer=scenery&&!distant?0x8000:0;
    const int depthLimit=distant?1100:32767;
    const float textureSize=size;
    float uy=(a.x-c.x)*inv,vy=(b.x-a.x)*inv;
    // Clip the horizontal span before sampling long, thin triangles.
    bool span=(x1-x0)*(y1-y0)>320;
    float iu=span&&du!=0?invRaster(du):0,iv=span&&dv!=0?invRaster(dv):0,iw=span&&du+dv!=0?-invRaster(du+dv):0;
    for(int y=y0;y<=y1;y++){
#ifdef VC_RAM
        if(distant&&(openLeft[y]>x1||openRight[y]<x0))continue;
#endif
        float u=(x0-a.x)*du+(y-a.y)*uy;
        float v=(x0-a.x)*dv+(y-a.y)*vy;
        int lo=x0,hi=x1;
        if(span){
            float left=0,right=x1-x0;
            auto limit=[&](float start,float inverse){
                float t=(-.0001f-start)*inverse;
                if(inverse>0&&left<t)left=t;
                else if(inverse<0&&right>t)right=t;
            };
            limit(u,iu);limit(v,iv);limit(1-u-v,iw);
            if(left>right+.0005f)continue;
            lo=x0+int(left);hi=x0+int(right);
            u+=(lo-x0)*du;v+=(lo-x0)*dv;
        }
#ifdef VC_RAM
        if(distant){
            int cut=max(0,int(openLeft[y])-lo);
            u+=cut*du;v+=cut*dv;lo+=cut;hi=min(hi,int(openRight[y]));
        }
#endif
        for(int x=lo;x<=hi;x++,u+=du,v+=dv){
            float w=1-u-v;
            if(u<-.0001f||v<-.0001f||w<-.0001f)continue;
            float iz=u*b.z+v*c.z+w*a.z;
            int depth=min(32767,int(12000*iz));
            if(depth>depthLimit)continue;
            if(depth<=int(zBuffer[y*160+x]&depthMask)||iz<=0)continue;
            uint32 rgb=tint<-1?uint16(-2-tint):0x8c51;
            if(tile){
                float t=textureSize*invRaster(iz);
                auto sample=[&](float q){
#ifdef __XTENSA__
                    int i;
                    asm("floor.s %0, %1, 0":"=a"(i):"f"(q));
                    return i&(size-1);
#else
                    return int(floorf(q))&(size-1);
#endif
                };
                int i=sample((u*b.u+v*c.u+w*a.u)*t);
                int j=sample((u*b.v+v*c.v+w*a.v)*t);
                int k=j*size+i;
                int index=(tile[32+(k>>1)]>>((k&1)*4))&15;
                if(!index)continue;
                rgb=tile[index*2]|(tile[index*2+1]<<8);
            }
            int shade=light;
            if(tint>=0){
                constexpr uint16 paint[]={0xe229,0x273c,0xe68b,0xf862,0xeeba};
                shade=light*(16+((rgb>>5)&63)*4)/268;
                rgb=paintOverride?paintOverride:localPaint?localPaint:paint[tint%5];
            }
            rgb=((((rgb&0xf800)*shade)>>8)&0xf800)|((((rgb&0x7e0)*shade)>>8)&0x7e0)|(((rgb&31)*shade)>>8);
            worldPixels[y][x]=uint16((rgb>>8)|(rgb<<8));
            zBuffer[y*160+x]=depth|layer;
        }
    }
}
struct Transform{float x,y,z,c,s;bool sprung=false;};
// Rotate around a point inside the body, not the tyre contact patch.
static inline void tilt(float& x,float& y,float& z){
    float h=z-.65f;
    z+=box.heave+x*box.bank+y*box.pitch;
    x-=h*box.bank;y-=h*box.pitch;
}
RASTER static void drawFace(const PackedFace& tri,const Transform& t,const uint8_t* tile,int tint=-1,int size=32){
    if(noBed&&scenery&&Room::id<0&&tri.v[0].z<384&&tri.v[1].z<384&&tri.v[2].z<384)return;
    RV a[3],out[4];int count=0;
    // Clip scenery between the chase camera and the player's back.
    const float nearZ=scenery?cameraClip:.35f;
    unsigned reject=31;
    for(int j=0;j<3;j++){
        auto p=tri.v[j];float x=p.x/64.f,y=p.y/64.f;
        auto& v=a[j];
        float h=p.z/64.f;
        if(t.sprung)tilt(x,y,h);
        v={t.x+t.c*x-t.s*y,t.y+h,t.z+t.s*x+t.c*y,p.u/64.f,p.v/64.f};
        reject&=(v.z<nearZ)|((v.x<-.78f*v.z)<<1)|((v.x>.78f*v.z)<<2)|
            ((v.y<-.55f*v.z)<<3)|((v.y>.34f*v.z)<<4);
    }
    if(reject)return;
    if(a[0].z>=nearZ&&a[1].z>=nearZ&&a[2].z>=nearZ){
        surfaceTri(project(a[0]),project(a[1]),project(a[2]),tile,tri.light,tint,size);
        return;
    }
    for(int j=0;j<3;j++){
        RV p=a[j],q=a[(j+1)%3];
        if(p.z>=nearZ)out[count++]=project(p);
        if((p.z>=nearZ)!=(q.z>=nearZ)){
            float f=(nearZ-p.z)*invRaster(q.z-p.z);
            out[count++]=project({p.x+f*(q.x-p.x),p.y+f*(q.y-p.y),nearZ,p.u+f*(q.u-p.u),p.v+f*(q.v-p.v)});
        }
    }
    for(int j=2;j<count;j++)surfaceTri(out[0],out[j-1],out[j],tile,tri.light,tint,size);
}
static int spriteFrame(const Actor& a){
    int direction=int(roundf((a.angle-viewYaw())*1.27323954f))&7;
    int model=a.model;
    if(fullCrowd){
        if(model==Ped::cop&&wanted>=3)
            model=wanted==3?Ped::vice1+int(script.hour%8):wanted==4?Ped::swat:wanted==5?Ped::fbi:Ped::army;
        if(model==Ped::hna&&Ramp::current>=0)
            model=Ped::cba+Ramp::current%(Ped::pgb-Ped::cba+1);
    }else if(model>=16)model=0;
    return model*64+(int(a.step)&7)*8+direction;
}
struct Prefetch{
    int model,count,ids[18];
    uint16 start[18];
    uint8_t mesh[7680],people[21*512];
};
static auto prefetch=reinterpret_cast<Prefetch*>(screen[60]);
static bool dataReady;
static int imageId(const Actor& a){
    int frame=spriteFrame(a);
    if(a.down>0&&roadCount)return -1-frame/64*8-clamp(int((4-a.down)*9),0,7);
    if(Life::enabled)return frame/64*512+Life::frame(a)*8+(frame&7);
    return frame;
}
static bool readSprite(void* dest,int id){
    if(id<0)return id>=-Ped::count*8&&packRead(dest,1536,2643968+(-1-id)*1536);
    if(!Life::enabled)return bulkRead(peopleFile,dest,1536,1536*id);
    return id<Ped::count*512&&bulkRead(peopleFile,dest,512,2048+512*id);
}
static void preload(){
    auto& buf=*prefetch;
    buf.model=-1;buf.count=0;
    int used=0;
    if(Room::id>=0)return;
    float s=sinf(viewYaw()),c=cosf(viewYaw()),back=chaseBack();
    for(int k=0;k<int(ARRAY_SIZE(actors)+ARRAY_SIZE(thrown));k++){
        auto& a=k<int(ARRAY_SIZE(actors))?actors[k]:thrown[k-ARRAY_SIZE(actors)];
        if(!a.active||k==driver)continue;
        float u=a.x-px,v=a.y-py,x=fabsf(u*c-v*s),z=back+u*s+v*c;
        if(z>36)continue;
        if(k<cars){
            if(buf.model>=0||a.model<cars||z<-3||x>.78f*z+5||onlyWheels)continue;
            auto& m=fleet[a.model-cars];
            if(vehicleData(m.index,buf.mesh,m.count*32+m.materials*64,512))buf.model=a.model;
        }else if(z>=1.1f&&x<=.77f*z+.8f&&buf.count<int(ARRAY_SIZE(buf.ids))){
            int f=imageId(a);
            if(find(buf.ids,buf.ids+buf.count,f)!=buf.ids+buf.count)continue;
            int n=Life::enabled&&f>=0?512:1536;
            if(used+n<=int(sizeof buf.people)&&readSprite(buf.people+used,f)){
                buf.start[buf.count]=used;buf.ids[buf.count++]=f;used+=n;
            }
        }
    }
}
static void drawLife(const uint8_t* src,float center,float base,float scale,int depth){
    if(src[0]<6||src[0]>26||src[1]<12||src[1]>26)return;
    float sx=scale/src[0],sy=scale/src[1],left=center-16*sx,top=base-46*sy;
    float ix=1/sx,iy=1/sy;
    int start=0,row=0;
    for(int y=max(0,int(top));y<=min(89,int(top+48*sy));y++){
        int v=int((y-top)*iy);if(unsigned(v)>=48)continue;
        while(row<v){start+=src[33+2*row];row++;}
        int x0=src[32+2*v],count=src[33+2*v];
        if(!count)continue;
        if(x0+count>32||start+count>768)return;
        int end=min(159,int(left+(x0+count)*sx));
        for(int x=max(0,int(left+x0*sx));x<=end;x++){
            int u=int((x-left)*ix)-x0;
            if(unsigned(u)>=unsigned(count)||zBuffer[y*160+x]>=depth)continue;
            int k=start+u,id=src[128+k/2]>>((k&1)*4)&15;
            if(!id)continue;
            worldPixels[y][x]=src[id*2]|(src[id*2+1]<<8);zBuffer[y*160+x]=depth;
        }
    }
}
#ifdef VC_RAM
// Each record is one skeleton pose in object space. Its projected vertices
// occupy the same transient workspace as the city pass, never the framebuffer.
static bool drawPedMesh(const Actor& actor,float x,float y,float z,bool seated=false,float lean=0){
    static int available;
    if(available<0)return false;
    FILE* fp=openData("ped3d.bin");
    if(!fp){available=-1;return false;}
    uint32 h[4];
    int model=spriteFrame(actor)/64;
    int frame=actor.down>0?64+clamp(int((4-actor.down)*9),0,7):
              Life::enabled?Life::frame(actor):int(actor.step)&7;
    auto buf=scratch.tiles;
    bool ok=unsigned(model)<Ped::count&&unsigned(frame)<72&&
        (available||(bulkRead(fp,h,16,0)&&!memcmp(h,"V3DP",4)&&h[1]==Ped::count&&h[2]==72&&h[3]==2048))&&
        bulkRead(fp,buf,2048,512+2048*(model*72+frame));
    fclose(fp);
    if(!ok){available=-1;return false;}
    available=1;
    int nv=buf[0]+256*buf[1],nf=buf[2]+256*buf[3];
    if(!nv||nv>255||!nf||4+6*nv+5*nf>2048)return false;
    auto idx=buf+4+nv*6;
    for(int i=0;i<3*nf;i++)if(idx[i]>=nv)return false;
    float angle=viewYaw()-actor.angle,c=cosf(angle),s=sinf(angle);
    if(actor.down>0){float t=4-actor.down;y+=max(0.f,t*(actor.roll-5*t));}
    auto v=reinterpret_cast<RV*>(buf+2048);
    for(int i=0;i<nv;i++){
        int16 p[3];memcpy(p,buf+4+6*i,6);
        float u=p[0]/4096.f,w=p[1]/4096.f,h=p[2]/4096.f;
        if(seated){
            float leg=clamp((.88f-h)*1.2f,0.f,1.f);
            u+=copysignf(.12f*leg,u);
            w+=.32f*(1-fabsf(2*leg-1))+.30f*max(0.f,h-.88f);
            h=h-.10f+.37f*leg;
            u-=lean*(h-.55f);
        }
        v[i]=project({x+c*u-s*w,y+h,max(.35f,z+s*u+c*w),0,0});
    }
    auto rgb=idx+3*nf;
    for(int i=0;i<nf;i++,idx+=3,rgb+=2){
        int color=rgb[0]+256*rgb[1];
        surfaceTri(v[idx[0]],v[idx[1]],v[idx[2]],nullptr,256,-2-color,0);
    }
    return true;
}
#endif
static void drawPerson(const Actor& a,float x,float y,float z){
    if(z<1.1f||z>60||fabsf(x)>.77f*z+.8f)return;
#ifdef VC_RAM
    if(drawPedMesh(a,x,y,z))return;
#endif
    int frame=imageId(a);
    auto pic=scratch.sprite;
    bool down=frame<0;
    if(dataReady)for(int i=0;i<prefetch->count;i++)if(prefetch->ids[i]==frame)
        pic=reinterpret_cast<uint8_t(*)[32]>(prefetch->people+prefetch->start[i]);
    if(pic==scratch.sprite&&!readSprite(pic,frame)){
        ready=false;error="People read";return;
    }
    float f=zoom?105.f*zoom:105.f;
    if(Life::enabled&&!down){
        drawLife(&pic[0][0],80+f*x/z,34-f*y/z,f/z,int(12000/z));return;
    }
    float scale=f/(24*z),left=80+f*x/z-16*scale,top=34-f*y/z-46*scale;
    int depth=int(12000/z);
    float width=scale;
    bool flip=down&&sinf(a.angle-yaw)<0;
    if(down){
        float t=4-a.down;
        top-=24*scale*max(0.f,t*(a.roll-5*t));
        width*=24.f/13;left=80+f*x/z-16*width;
    }
    for(int j=max(0,int(top));j<=min(89,int(top+48*scale));j++){
        int v=int((j-top)/scale);if(unsigned(v)>=48)continue;
        for(int i=max(0,int(left));i<=min(159,int(left+32*width));i++){
            int u=int((i-left)/width);
            if(flip)u=31-u;
            if(unsigned(u)>=32||!pic[v][u]||zBuffer[j*160+i]>=depth)continue;
            uint16 col=unpack332(pic[v][u]);
            worldPixels[j][i]=uint16(col>>8|col<<8);zBuffer[j*160+i]=depth;
        }
    }
}
static bool drawChunk(int i,int j,const Transform& t,int budget){
    uint32 start=offsets[j][i],end=offsets[j][i+1];
    if(start==end)return true;
    uint16 info[2];
    if(!seekWorld(start,info,4))return false;
    int n=info[0],tiles=info[1];
    int bytes=tiles*160+min(tiles,24)*384;
    if(n>1152||tiles>48||end<start||end-start!=8196+bytes+n*sizeof(PackedFace)){
        ready=false;error="Bad chunk";return false;
    }
    if(!n)return true;
    if(!seekWorld(start+8196,scratch.tiles,bytes))return false;
    for(int remaining=min(n,budget);remaining>0;remaining-=64){
        int count=min(remaining,64);
        if(!bulkRead(worldFile,batch,count*sizeof(PackedFace))){ready=false;error="Chunk read";return false;}
        for(int k=0;k<count;k++){
            auto& f=batch[k];int id=f.tile;
            drawFace(f,t,id<tiles?scratch.tiles+id*160+min(id,24)*384:nullptr,-1,id<24?32:16);
        }
    }
    return true;
}
static bool nearCar(int model,const Transform& t){
    auto fp=openData("cars.bin");
    bool ok=fp!=nullptr;
    long offset=nearOffsets[model]*sizeof(PackedFace);
    for(int n=nearOffsets[model+1]-nearOffsets[model];ok&&n>0;n-=64){
        int count=min(n,64);
        if(!bulkRead(fp,batch,count*sizeof(PackedFace),offset)){ok=false;break;}
        offset=-1;
        for(int i=0;i<count;i++){
            auto& f=batch[i];int id=f.tile&127;
            if(id>=int(ARRAY_SIZE(paintTextures))){ok=false;break;}
            drawFace(f,t,paintTextures[id],f.tile&128?model:-1,16);
        }
    }
    if(fp)fclose(fp);
    if(!ok){error="Cars SD read";ready=false;}
    return ok;
}
struct PaintSet{uint8_t ids[4],tiles[4][544];};
static PaintSet* closePaint;
static void carPanels(int model,const Transform& t){
    constexpr int n=240;
    static_assert(n*32<=sizeof pose);
    if(lastPose!=-10-model){
        bool ok=closePaint&&packRead(closePaint,sizeof(PaintSet),14848+10240*model)&&
                packRead(pose,32*n,17408+10240*model);
        if(!ok){
            closePaint=nullptr;
            auto f=openData("cars.bin");
            ok=bulkRead(f,pose,32*n,32*nearOffsets[model]);
            if(f)fclose(f);
        }
        lastPose=-1;
        if(!ok)return;
        lastPose=-10-model;
    }
    for(int k=0;k<n;k++){
        PackedFace f;memcpy(&f,reinterpret_cast<uint8_t*>(pose)+k*32,32);
        int id=f.tile&127;
        if(id>=int(ARRAY_SIZE(paintTextures)))continue;
        int j=0;
        if(closePaint)while(j<4&&closePaint->ids[j]!=id)j++;
        bool hd=closePaint&&j<4;
        drawFace(f,t,hd?closePaint->tiles[j]:paintTextures[id],f.tile&128?model:-1,hd?32:16);
    }
}
static void chassis(int model,const Transform& t){
    for(int j=carOffsets[model];j<carOffsets[model+1];j++){
        auto f=expand(Core::mesh.triangles[j],Core::mesh.points+Core::mesh.base[model]);
        drawFace(f,t,paintTextures[f.tile&127],f.tile&128?model:-1,16);
    }
}
static void extraCar(int model,const Transform& t){
    auto& m=fleet[model-cars];
    int size=m.count*32+m.materials*64;
    static int cached=-1;
    bool mine=driver>=0&&model==actors[driver].model;
    static_assert(sizeof pose>=7680);
    auto mem=mine?reinterpret_cast<uint8_t*>(pose):scratch.tiles;
    if(dataReady&&prefetch->model==model)mem=prefetch->mesh;
    else if(!mine||cached!=m.index||lastPose!=-2){
        if(!vehicleData(m.index,mem,size,512))return;
        if(mine){cached=m.index;lastPose=-2;}
    }
    auto data=mem+m.materials*64;
    for(int i=0;i<m.count;i++){
        PackedFace f;memcpy(&f,data+32*i,32);
        int id=f.tile&127;
        if(id<m.materials)drawFace(f,t,mem+id*64,f.tile&128?m.index:-1,8);
    }
}
static bool fastMode=true;
RASTER static void drawWheels(const Actor& a,const Transform& t){
    auto& set=rig(a.model);
    bool loadedRim=false;
    bool playerWheels=driver>=0 && &a==&actors[driver] && rideKind(a.model)<2;
    for(int k=0;k<6;k++){
        auto p=set.mounts[k];
        if(!p.x&&!p.y)continue;
        float roll=playerWheels?box.wheel[k]:a.roll;
        float r=cosf(roll)*set.scale,s=sinf(roll)*set.scale;
        float steer=p.y>0?a.steer:0;
        Transform axle={t.x+t.c*p.x-t.s*p.y,t.y+p.z+(playerWheels?box.contact[k]:0),t.z+t.s*p.x+t.c*p.y,
                        cosf(viewYaw()-a.angle-steer),sinf(viewYaw()-a.angle-steer)};
        if(axle.z<-.6f||fabsf(axle.x)>.78f*axle.z+1)continue;
        if(axle.y+.85f*set.scale<-.55f*axle.z)continue;
        if(!loadedRim&&(!fastMode||onlyWheels))
            loadedRim=packRead(scratch.tiles,110*32,512+set.model*3584);
        if(!loadedRim){
            // Sample every other point of the original 14-sided tyre ring.
            static constexpr int8_t rim[][2]={{0,32},{25,20},{31,-7},{14,-29},{-14,-29},{-31,-7},{-25,20}};
            float w=copysignf(set.scale,p.x)*(wideTyres?2:1);
            auto vertex=[&](int i,int x){
                int y=rim[i][0],z=rim[i][1];
                return PackedVertex{int16(x*w),int16(y*r+z*s),int16(z*r-y*s),int16(32+y),int16(32-z)};
            };
            auto tile=paintTextures[4];
            PackedVertex hub{int16(14*w),0,0,32,32};
            auto a0=vertex(6,12),b0=vertex(6,-14);
            for(int j=0;j<7;j++){
                auto a1=vertex(j,12),b1=vertex(j,-14);
                drawFace({0,235,{a0,a1,hub}},axle,tile,-1,16);
                drawFace({0,76,{a0,b0,b1}},axle,tile,-1,16);
                drawFace({0,76,{a0,b1,a1}},axle,tile,-1,16);
                a0=a1;b0=b1;
            }
            continue;
        }
        for(int i=0;i<110;i++){
            PackedFace face;memcpy(&face,scratch.tiles+32*i,32);
            if(face.tile>=ARRAY_SIZE(paintTextures))continue;
            for(auto& v:face.v){
                float y=v.y*r+v.z*s,z=v.z*r-v.y*s;
                v.x=int16(roundf(v.x*copysignf(set.scale,p.x)*(wideTyres?2:1)));
                v.y=int16(roundf(y));v.z=int16(roundf(z));
            }
            drawFace(face,axle,paintTextures[face.tile],-1,16);
        }
    }
}
// A small contact shadow on pixels at the ground depth; never darken a wall in front.
static void shadow(float x,float y,float z,float rx,float rz){
    if(z<1.5f||y>-.2f)return;
    float f=zoom?105.f*zoom:105.f;
    float u=80+f*x/z,v=34-f*y/z,w=f*rx/z,h=max(1.f,-f*y*rz/(z*z));
    for(int j=max(0,int(v-h));j<=min(89,int(v+h));j++){
        float dy=(j-v)/h;
        for(int i=max(0,int(u-w));i<=min(159,int(u+w));i++){
            float r=sq((i-u)/w)+dy*dy;
            int depth=zBuffer[160*j+i];
            if(r>1||!depth||fabsf(12000.f/depth-z)>rz+.65f)continue;
            auto& p=worldPixels[j][i];
            auto half=uint16((p&0xdef7)>>1);
            p=r<.65f?half:uint16(half+((half&0xdef7)>>1));
        }
    }
}
static void shrinkTile(uint8_t* dst,const uint8_t* src,int w,int out){
    memcpy(dst,src,32);
    for(int y=0;y<out;y++)for(int x=0;x<out;x+=2){
        int step=w/out,p=(y*step+step/2)*w+x*step+step/2;
        auto sample=[&](int i){return (src[32+i/2]>>((i&1)*4))&15;};
        dst[32+(y*out+x)/2]=sample(p)|(sample(p+step)<<4);
    }
}
struct DistantCell{
    uint32 tag;uint16 count,tiles;
    PackedFace faces[56];
    uint8_t texture[12][64];
};
struct DistantGrid{DistantCell cell[9];};
static DistantGrid* skyline;
static uint32 horizonRows[3][4];
static int horizonId=-1;
static bool drawHorizon(float s,float c,float back,float height){
    int cx=currentCell%64/2,cy=currentCell/64/2;
    // Keep near surfaces in front even when the low-detail walls differ slightly.
    distant=true;
#ifdef VC_RAM
    for(int y=0;y<90;y++){
        auto row=zBuffer+160*y;
        int lo=0,hi=159;
        while(lo<160&&(row[lo]&0x8000))lo++;
        while(hi>lo&&(row[hi]&0x8000))hi--;
        openLeft[y]=lo;openRight[y]=hi;
    }
#endif
    for(int j=max(0,cy-1);j<=min(31,cy+1);j++){
        auto row=horizonRows[j-cy+1];
        int first=max(0,cx-1),last=min(31,cx+1);
        if(horizonId!=cx+32*cy&&!bulkRead(horizonFile,row,4*(last-first+2),4+4*(j*32+first)))return false;
        for(int i=first;i<=last;i++){
            float x=i*128-1984-px,y=j*128-1984-py;
            Transform t={c*x-s*y,-height,back+s*x+c*y,c,s};
            uint32 a=row[i-first],b=row[i-first+1];if(a==b||t.z<-80||fabsf(t.x)>.78f*t.z+117)continue;
            if(fastMode&&skyline){
                auto& d=skyline->cell[i%3+3*(j%3)];
                if(d.tag!=a){
                    uint16 meta[2];
                    if(a<4104||!bulkRead(horizonFile,meta,4,a)||meta[0]>512||meta[1]>32||
                       b-a!=4u+meta[1]*160+meta[0]*32)return false;
                    d.count=min(int(meta[0]),56);d.tiles=min(int(meta[1]),12);
                    if(!bulkRead(horizonFile,scratch.tiles,d.tiles*160,a+4)||
                       !bulkRead(horizonFile,d.faces,d.count*32,a+4+meta[1]*160))return false;
                    for(int k=0;k<d.tiles;k++)shrinkTile(d.texture[k],scratch.tiles+160*k,16,8);
                    d.tag=a;
                }
                for(int k=0;k<d.count;k++){
                    auto& f=d.faces[k];
                    drawFace(f,t,f.tile<d.tiles?d.texture[f.tile]:nullptr,-1,8);
                }
                continue;
            }
            uint16 header[2];
            if(!bulkRead(horizonFile,header,4,a))return false;
            int n=header[0],tiles=header[1];
            if(n>512||tiles>32||a>b||b-a!=4u+tiles*160+n*32||
               !bulkRead(horizonFile,scratch.tiles,tiles*160))return false;
            for(int left=min(n,t.z>140?96:320);left>0;left-=64){
                int count=min(64,left);
                if(!bulkRead(horizonFile,batch,32*count))return false;
                for(int k=0;k<count;k++){
                    auto& f=batch[k];
                    drawFace(f,t,f.tile<tiles?scratch.tiles+160*f.tile:nullptr,-1,16);
                }
            }
        }
    }
    horizonId=cx+32*cy;distant=false;
    for(auto& d:zBuffer)d&=0x7fff;
    return true;
}
// Nine world-space cells, reused across turns and when crossing cell borders.
// city.py puts the largest surfaces first. Keep 8x8 samples of their materials.
struct FastCell{
    uint32 tag;int n,materials;
    PackedFace faces[136];
    uint8_t tiles[20][64];
};
static FastCell* cacheCells[9];
#ifdef VC_RAM
// A 3x3 neighbourhood usually has fewer than seven cells on screen. Lend
// storage from a cell behind the camera when a visible one has no backing.
static unsigned cellPass,seenPass[9];
static void touchCell(int slot){
    seenPass[slot]=cellPass;
    if(cacheCells[slot])return;
    cacheCells[slot]=(FastCell*)calloc(1,sizeof(FastCell));
    if(cacheCells[slot])return;
    int oldest=-1;
    for(int i=0;i<9;i++)if(cacheCells[i]&&seenPass[i]!=cellPass&&
        (oldest<0||seenPass[i]<seenPass[oldest]))oldest=i;
    if(oldest>=0)swap(cacheCells[slot],cacheCells[oldest]);
}
#endif
struct CenterFaces{PackedFace faces[276];};
struct CenterTiles{uint8_t tiles[38][160];};
static CenterFaces* centerFaces;
static CenterTiles* centerTiles;
static uint32 centerTag;
static int centerCount,centerMaterials;
// In a vehicle the player's 32 KiB texture is idle. Use it for the other
// three closest cells, so their geometry is present before crossing a seam.
struct ExtraCell{uint32 tag;int n,materials;CenterFaces mesh;uint8_t tiles[18][64];};
struct RoadView{ExtraCell slot[3];PaintSet paint;};
static_assert(sizeof(RoadView)<=sizeof tex);
static RoadView* roadView;
#include "blocks.inc"
static bool playerTexture(){
    if(!roadView)return true;
    roadView=nullptr;closePaint=nullptr;
    auto fp=vertices==1153?openData("player.raw"):poseFile;
    bool ok=bulkRead(fp,tex,sizeof tex,vertices==1153?0:poseOffset-sizeof tex);
    if(fp&&fp!=poseFile)fclose(fp);
    if(!ok){error="Player texture";ready=false;}
    return ok;
}
static void initGeometryCache(){
#ifndef ESP_PLATFORM
    if(originalItems)for(int i=0;i<genCount;i++){
        auto& g=generators[i];
        printf("GEN %d %d %.2f %.2f %.2f %.2f\n",g.model,g.uses,g.pos.x,g.pos.y,g.pos.z,g.heading);
    }
#endif
    // The front 10 KiB now hold live mission slots and the core data cache.
    // No zone or car generator opcodes are executed after this transition.
    static_assert(sizeof(DistantGrid)<=sizeof vars-liveGlobals);
    static_assert(sizeof(CenterFaces)<=sizeof zones&&sizeof(CenterTiles)<=sizeof generators);
    skyline=new(static_cast<void*>(vars+liveGlobals/4)) DistantGrid{};
    centerFaces=new(static_cast<void*>(zones)) CenterFaces;
    centerTiles=new(static_cast<void*>(generators)) CenterTiles;
}
static bool fastChunk(int i,int j,const Transform& t){
    uint32 pos=offsets[j][i],end=offsets[j][i+1];
    if(pos==end)return true;
    int x=currentCell%64+i-1,y=currentCell/64+j-1;
#ifdef VC_RAM
    touchCell(x%3+3*(y%3));
#endif
    auto& p=cacheCells[x%3+3*(y%3)];
    if(!p){
#ifdef ESP_PLATFORM
        if(heap_caps_get_free_size(MALLOC_CAP_8BIT)<sizeof(FastCell)+7250)return drawChunk(i,j,t,140);
#endif
        p=(FastCell*)calloc(1,sizeof(FastCell));
        if(!p)return drawChunk(i,j,t,140);
    }
    bool center=i==1&&j==1&&centerFaces&&!Room::lobby;
    int sx=px<(currentCell%64)*64-2016?0:2,sy=py<(currentCell/64)*64-2016?0:2;
    ExtraCell* extra=nullptr;
    if(roadView&&!center&&(i==1||i==sx)&&(j==1||j==sy))
        extra=&roadView->slot[i==1?0:j==1?1:2];
    if(Blocks::render(*p,center,extra,pos,x+64*y,t))return true;
    if(p->tag!=pos||(center&&centerTag!=pos)||(extra&&extra->tag!=pos)){
        uint16 info[2];
        if(!seekWorld(pos,info,4))return false;
        int n=info[0],tiles=info[1],size=160*tiles+384*min(24,tiles);
        if(pos<16392||n>1152||tiles>48||end<pos||end-pos!=8196+size+n*32){
            ready=false;error="Bad chunk";return false;
        }
        p->tag=0;p->materials=min(tiles,20);p->n=min(n,int(ARRAY_SIZE(p->faces)));
        if(tiles&&!seekWorld(pos+8196,scratch.tiles,center||extra?size:p->materials*544))return false;
        for(int k=0;k<p->materials;k++)shrinkTile(p->tiles[k],scratch.tiles+544*k,32,8);
        if(p->n&&!seekWorld(pos+8196+size,p->faces,p->n*32))return false;
        if(center){
            centerMaterials=min(tiles,38);
            for(int k=0;k<centerMaterials;k++)
                shrinkTile(centerTiles->tiles[k],scratch.tiles+160*k+384*min(24,k),k<24?32:16,16);
            centerCount=min(n-p->n,276);
            if(centerCount&&!seekWorld(pos+8196+size+p->n*32,centerFaces->faces,centerCount*32))return false;
            centerTag=pos;
        }else if(extra){
            extra->n=min(n-p->n,276);extra->materials=min(tiles,38);
            for(int k=20;k<extra->materials;k++)
                shrinkTile(extra->tiles[k-20],scratch.tiles+160*k+384*min(24,k),k<24?32:16,8);
            if(extra->n&&!seekWorld(pos+8196+size+p->n*32,extra->mesh.faces,extra->n*32))return false;
            extra->tag=pos;
        }
        p->tag=pos;
    }
    for(int k=0;k<p->n+(center?centerCount:extra?extra->n:0);k++){
        auto& f=k<p->n?p->faces[k]:(center?centerFaces:&extra->mesh)->faces[k-p->n];
        if(center)drawFace(f,t,f.tile<centerMaterials?centerTiles->tiles[f.tile]:nullptr,-1,16);
        else if(extra&&f.tile>=20&&f.tile<extra->materials)drawFace(f,t,extra->tiles[f.tile-20],-1,8);
        else drawFace(f,t,f.tile<p->materials?p->tiles[f.tile]:nullptr,-1,8);
    }
    return true;
}
static void syncActors();
static void finishPlayer();
// After INITIAL, the set pieces, mission object pool and intro strings are
// no longer accessed. Keep close-up geometry here without another heap block.
static void drawDetail(float s,float c,float back,float height){
    static int tag=-1,count;
    static_assert(sizeof pieces>=56*32&&sizeof objects>=40*32&&sizeof textKeys>=15*64);
    int sx=int((px+2048)/32),sy=int((py+2048)/32),slot=sx+128*sy;
    if(slot!=tag){
        tag=slot;count=0;
        auto f=openData("detail.bin");
        if(!f)return;
        uint32 h;uint16 id;
        if(bulkRead(f,&h,4,0)&&!memcmp(&h,"VCD1",4)&&bulkRead(f,&id,2,4+2*slot)&&id&&
           bulkRead(f,scratch.tiles,4096,33280+4096*(id-1))){
            memcpy(&count,scratch.tiles,4);
            if(unsigned(count)>96)count=0;
            memcpy(pieces,scratch.tiles+4,56*32);
            memcpy(objects,scratch.tiles+4+56*32,40*32);
            memcpy(textKeys,scratch.tiles+3076,15*64);
        }
        fclose(f);
    }
    float x=sx*32-2032-px,y=sy*32-2032-py;
    Transform t={c*x-s*y,-height,back+s*x+c*y,c,s};
    for(int k=0;k<count;k++){
        PackedFace f;
        memcpy(&f,k<56?reinterpret_cast<uint8_t*>(pieces)+k*32:reinterpret_cast<uint8_t*>(objects)+(k-56)*32,32);
        if(f.tile<15)drawFace(f,t,reinterpret_cast<uint8_t*>(textKeys)+64*f.tile,-1,8);
    }
}
RASTER static void shadeRows(int first,int end){
    for(int y=first;y<end;y++)for(int x=0;x<160;x++){
        int d=zBuffer[y*160+x];if(d)worldPixels[y][x]=lit(worldPixels[y][x],d);
    }
}
static void lightScene();
static void vehicleLights(float s,float c,float back,float height){
    if(onlyWheels)return;
    bool dark=script.hour>=19||script.hour<6||weather==2||weather==3;
    if(dark&&driver>=0&&rideKind(actors[driver].model)<2&&Stunt::id<0&&fabsf(viewYaw()-yaw)<1.f){
        // Approximate the headlight footprint on road pixels in camera space.
        for(int y=36;y<90;y++){
            float z=(height-foot)*105/(y-34),ahead=z-back;
            if(ahead<2||ahead>25)continue;
            int width=min(79,int((1.45f+.21f*ahead)*105/z));
            int brightness=int(64*(25-ahead)/23);
            int center=80+int(tanf(yaw-viewYaw())*ahead*105/z);
            for(int x=max(-width,-center);x<=min(width,159-center);x++){
                int depth=zBuffer[y*160+center+x];
                if(fabsf(depth*z-12000)>1800)continue;
                int gain=brightness*(width-abs(x))/width;
                auto& v=worldPixels[y][center+x];
                int p=uint16(v>>8|v<<8);
                int col=min(31,(p>>11)+gain/4)*2048+min(63,((p>>5)&63)+gain/2)*32+min(31,(p&31)+gain/6);
                v=uint16(col>>8|col<<8);
            }
        }
    }
    for(int k=0;k<cars;k++){
        auto& a=actors[k];if(!a.active||a.wreck||(k==driver&&carCamera==2))continue;
        int id=catalogId(a.model);
        if(unsigned(id)>=ARRAY_SIZE(lamps))continue;
        float u=a.x-px,v=a.y-py,x=c*u-s*v,z=back+s*u+c*v;
        if(z<1||z>(zoom?60:fastMode?36:65))continue;
        float ca=cosf(viewYaw()-a.angle),sa=sinf(viewYaw()-a.angle);
        bool rear=x*sa<z*ca;
        auto p=lamps[id][rear];
        auto lamp=[&](float lateral,float along,float up,int rgb){
            if(k==driver&&rideKind(a.model)<2)tilt(lateral,along,up);
            float depth=z+sa*lateral+ca*along;
            if(depth<.8f)return;
            float f=105.f*max(zoom,1)/depth;
            int cx=int(80.5f+(x+ca*lateral-sa*along)*f),cy=int(34.5f+(height-a.z-up)*f);
            int w=clamp(int(f*.135f),0,4);
            for(int j=cy-w/2;j<=cy+w/2;j++)for(int i=cx-w;i<=cx+w;i++){
                if(unsigned(i)>=160||unsigned(j)>=90)continue;
                int d=zBuffer[j*160+i];
                if(d&&(depth-.38f)*d<12000&&(depth+1.15f)*d>12000)
                    worldPixels[j][i]=uint16(rgb>>8|rgb<<8);
            }
        };
        bool stop=k==driver?braking:a.action>0;
        for(int side:{-1,1}){
            if(rear||dark)lamp(side*p.x/64.f,p.y/64.f,p.z/64.f,
                !rear?0xfffa:stop?0xfa44:k==driver&&speed<-.4f?0xffff:dark?0xf881:0xa800);
            if(id==fixedCars+10&&(wanted||(k==driver&&siren)))
                lamp(side*.42f,0,1.58f,((int(signalClock*7)&1)==(side>0))?0xf800:0x245f);
        }
    }
}
#include "roomview.inc"
#include "sea.inc"
#if defined(VC_RAM) && defined(__XTENSA__)
namespace FX {static void refill();}
#endif
static void drawStreet(){
    if(driver<0&&!playerTexture())return;
    if(driver>=0&&fastMode&&!roadView){
        roadView=new(static_cast<void*>(tex)) RoadView{};
        closePaint=&roadView->paint;lastPose=-1;
    }
    float s=sinf(viewYaw()),c=cosf(viewYaw());
    float back=chaseBack(),height=foot+chaseHeight();
    cameraClip=zoom?.45f:driver<0?3.8f:back*.57f;
    // On a descending beach the sand under the camera is inside the
    // usual wall clipping plane. Keep that strip in front of the ocean.
    if(Room::id<0&&!zoom&&foot<9&&sea(px,py))cameraClip=1.5f;
    if(!Core::weatherPage(weather)){error="Core weather";ready=false;return;}
    for(int i=0;i<9;i++){
        int a=Core::sky[script.hour][i],b=Core::sky[(script.hour+1)%24][i];
        lighting[i]=a+(b-a)*script.minute/60;
    }
    if(Room::id>=0){
        float indoor=Room::lobby?clamp((230.5f-px)*.25f,0.f,1.f):1;
        int warm[]={114,106,82};
        for(int i=0;i<3;i++)lighting[i]+=int((warm[i]-lighting[i])*indoor);
    }
    paletteLight();
    memset(zBuffer,0,sizeof zBuffer);
    if(Room::id>=0&&(!Room::lobby||px<225)){
        Room::draw(s,c);
        syncActors();
        shadow(0,-1.95f,4.35f,.5f,.35f);
    }else{
    for(int y=0;y<90;y++){
        uint16 rgb=sky(y);
        fill_n(worldPixels[y],160,uint16(rgb>>8|rgb<<8));
    }
    constexpr int order[]={4,1,3,5,7,0,2,6,8};
    scenery=true;
#ifdef VC_RAM
    ++cellPass;
    if(roadView)roadView->spare.n=0;
#endif
    for(int slot:order){
        int i=slot%3,j=slot/3;
        float x=(currentCell%64+i-1)*64-2016-px,y=(currentCell/64+j-1)*64-2016-py;
        Transform t={c*x-s*y,-height,back+s*x+c*y,c,s};
        if(t.z<-58||fabsf(t.x)>.78f*t.z+82)continue;
        float dist=sq(max(0.f,fabsf(x)-32))+sq(max(0.f,fabsf(y)-32));
        if(Room::lobby&&dist>45*45)continue;
        if(fastMode){if(!fastChunk(i,j,t))return;}
        else if(!drawChunk(i,j,t,dist<28*28?1152:dist<52*52?512:192))return;
#if defined(VC_RAM) && defined(__XTENSA__)
        // The block's transformed vertices are dead; the next block has
        // not touched scratch yet. Decouple audio from long render frames.
        FX::refill();
#endif
    }
    if(fastMode&&cacheActive)drawDetail(s,c,back,height);
    markTime(1);
    if(Room::lobby){
        Room::drawLobby(s,c,back,height);
        for(auto& d:zBuffer)d&=0x7fff;
    }else if(!drawHorizon(s,c,back,height)){error="Horizon read";ready=false;return;}
    drawSea(s,c,back,height);
    markTime(2);
    scenery=false;
    syncActors();
    for(auto& a:thrown)if(a.active){
        float dx=a.x-px,dy=a.y-py;
        drawPerson(a,c*dx-s*dy,a.z-height,back+s*dx+c*dy);
    }
    if(driver<0&&(foot>=6||!sea(px,py)))shadow(0,foot-height,back,.5f,.35f);
    constexpr int extra=ARRAY_SIZE(actors)+1;
    for(int k=0;k<extra+int(ARRAY_SIZE(cast));k++){
        auto& a=k>=extra?cast[k-extra]:k==extra-1?passenger:actors[k];
        if(!a.active||(&a==&passenger&&aboard))continue;
        if(k==driver&&carCamera==2)continue;
        float dx=a.x-px,dy=a.y-py,x=c*dx-s*dy,z=back+s*dx+c*dy;
        if(k!=driver&&z>(zoom?100:fastMode?(k<cars?58:36):65))continue;
        if(k>=cars&&(k<extra||k>=extra+castCars)){shadow(x,a.z-height,z,.42f,.32f);drawPerson(a,x,a.z-height,z);continue;}
        if(z<-3||fabsf(x)>.78f*z+5)continue;
        Transform t={x,a.z-height,z,cosf(viewYaw()-a.angle),sinf(viewYaw()-a.angle),k==driver&&rideKind(a.model)<2};
        shadow(x,t.y,z,1.3f+fabsf(t.s)*1.25f,1.3f+fabsf(t.c)*1.4f);
        localPaint=a.wreck?0x2104:a.paint;
        if(!onlyWheels){
            if(a.model>=cars)extraCar(a.model,t);
            else if(!fastMode&&z<16){if(!nearCar(a.model,t))return;}
            else{
                if(k==driver&&fastMode)carPanels(a.model,t);
                chassis(a.model,t);
            }
        }
        localPaint=0;
        if(onlyWheels||z<(fastMode?15:48))drawWheels(a,t);
        if(rideKind(a.model)==1&&(k==driver||(!a.parked&&!a.wreck))){
            Actor rider=a;rider.model=k==driver?0:Ped::jmoto;rider.anim=Life::Idle;rider.step=0;
#ifdef VC_RAM
            if(z>1.1f&&drawPedMesh(rider,x,t.y,z,true,k==driver?box.bank:0))continue;
#endif
            drawPerson(rider,x,t.y-.04f,z-.08f);
        }
    }
    }
    markTime(3);
#if defined(VC_RAM) && defined(__XTENSA__)
    FX::refill();
#endif
    lightScene();
    if(Room::id<0)vehicleLights(s,c,back,height);
    markTime(4);
    finishPlayer();
    for(int y=134;y>=0;y--){
        auto src=worldPixels[y*2/3],dst=screen[y];
        for(int x=237,i=158;x>=0;x-=3,i-=2){
            uint16 a=src[i],b=src[i+1];
            dst[x]=dst[x+1]=a;dst[x+2]=b;
        }
    }
    markTime(5);
    if(weather==2&&Room::id<0){
        static int rain;rain=(rain+11)%135;
        for(int i=0;i<88;i++){
            int y=(i*41+rain)%135,x=(i*131+y/3)%237;
            for(int j=0;j<5&&y+j<135;j++)screen[y+j][x+j/3]=0x9bd6;
        }
    }
}
struct WeaponPoint{int8_t x,y,z;uint8_t rgb;};
static_assert(sizeof(DistantGrid)+1024<=sizeof vars-liveGlobals);
static int heldModel;
static WeaponPoint* handMesh(){return reinterpret_cast<WeaponPoint*>(skyline+1);}
static int actionFrame(int w){
    if(jumpHeight>0)return 64+clamp(int(4-jumpSpeed*.8f),0,7);
    if(punch>0&&kicking)return 72+clamp(int(8-16*punch),0,7);
    if(reloadTime>0&&w>=16)return 64+8*(w<=17?13:12)+clamp(int(8-reloadTime*(w>=31?4.4f:8.8f)),0,7);
    if(crouched)return w>=16?176+clamp(int(4-shotFlash*10),0,7):191;
    if(punch>0&&w>1&&w<12){
        int k=w==11?4:w==3||w==4||w==6||w==7?3:2;
        return 64+8*k+clamp(int(8-16*punch),0,7);
    }
    if(shotFlash>0&&w>=12){
        int k=w<16?5:w<=17?6:w>=23&&w<=26?7:w>=19&&w<=21?8:w==31?10:w==30||w==32?11:9;
        return 64+8*k+clamp(int(7-shotFlash*(k==5?14:22)),0,7);
    }
    return -1;
}
// IDs 216..375 follow action.bin and the fall/landing bank in motion.bin.
// Each life.bin record also holds the matching weapon transform.
static int stridePose(int w){
    auto gait=[](int start,int count){return start+clamp(int(phase*(count/16.f)),0,count-1);};
    if(punch>0){
        if(w<=1&&body.combo>0)return (body.combo==1?80:88)+clamp(int(8-16*punch),0,7);
        return -1;
    }
    if(motion&&body.reverse)return gait(motion==1?20:32,12);
    if(w==29)return motion?gait(motion==1?148:154,6):gait(144,4);
    if((w>=18&&w<=22)||w>=27)return motion?gait(motion==1?112:124,12):gait(104,8);
    if(motion==2&&w>=16)return gait(136,8);
    if(motion){
        if(body.stride<.26667f)return clamp(int(body.stride*15),0,3);
        return motion==2&&body.running>.7f&&w<=1?gait(44,12):-1;
    }
    if(body.fight>0&&w<=1)return 96+int(body.idle*6)%8;
    if(body.stopped>0)return (body.rightFoot?12:4)+clamp(int(8-12.5f*body.stopped),0,7);
    if(body.tired&&body.idle<3.8f)return 56+int(body.idle*7.5f)%8;
    if(!w&&body.idle>=8&&body.idle<11)return 64+clamp(int((body.idle-8)*5.333333f),0,15);
    return -1;
}
static bool readPose(bool worker=false){
    if(betweenPoses){lastPose=-1;betweenPoses=false;}
    if(body.death||body.hit>0||body.land>0){
        int id=body.death?clamp(int(body.death*12),0,11):
            body.hit>0?12+clamp(int(7-body.hit*13),0,6):19+clamp(int(5-body.land*16.66f),0,4);
        if(lastPose==192+id)return true;
        if(packRead(pose,vertices*6,88064+(outfitId*24+id)*8192)){
            lastPose=192+id;return true;
        }
        lastPose=-1;
    }
    int w=handWeapon(),act=actionFrame(w);
    int frame=punch>0?48+clamp(int(16-32*punch),0,15):motion*16+int(phase);
    if((act>=0&&lastPose!=act)||(w&&heldModel!=w)){
        auto f=openData("action.bin");
        uint32 h[4];
        if(bulkRead(f,h,16,0)&&!memcmp(h,"VCA2",4)&&h[1]==13&&h[2]==16&&h[3]==8192){
            if(w&&heldModel!=w)heldModel=bulkRead(f,handMesh(),1024,512+(w-1)*1024)?w:0;
            if(act>=0&&lastPose!=act){
                lastPose=-1;
                if(bulkRead(f,pose,vertices*6,33280+(outfitId*128+act-64)*8192))lastPose=act;
            }
        }
        if(f)fclose(f);
    }
    if(act>=0&&lastPose==act)return true;
    if(Life::enabled&&act<0){
        int id=stridePose(w);
        if(id>=0){
            if(lastPose==216+id)return true;
            if(!bulkRead(peopleFile,&skinFrame,24+vertices*6,34605056+8192*(160*outfitId+id))){
                if(!worker){ready=false;error="Life pose";}
                return false;
            }
            lastPose=216+id;return true;
        }
    }
    if(frame==lastPose)return true;
    size_t size=vertices*6;
    if(!bulkRead(poseFile,pose,size,poseOffset+frame*size)){
        if(!worker){ready=false;error="Pose read";}return false;
    }
    lastPose=frame;return true;
}
static void miniMap(){
    float s=sinf(yaw),c=cosf(yaw);
    float u=24+(px+2048-currentCell%64*64)*.25f,v=40-(py+2048-currentCell/64*64)*.25f;
    for(int y=-16;y<=16;y++)for(int x=-16;x<=16;x++){
        int r=x*x+y*y;if(r>256)continue;
        int i=int(u+x),j=int(v+y);
        uint16 a=unpack332(mapPixels[j*64+i]);
        screen[y+114][x+21]=r>218?0:r>190?0xffff:uint16(a>>8|a<<8);
    }
    for(int i=-2;i<=5;i++){
        int r=(5-i)/2;
        for(int j=-r;j<=r;j++){
            int x=21+int(roundf(s*i+c*j)),y=114+int(roundf(-c*i+s*j));
            screen[y][x]=abs(j)==r?0:0xc0ff;
        }
    }
}
