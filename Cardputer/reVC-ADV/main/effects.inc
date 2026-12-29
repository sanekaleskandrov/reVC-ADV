// Four independent cursors: drivetrain, siren, tyres/horn and one-shots.
// Only commit positions for frames actually accepted by the audio device.
namespace FX {
static FILE* file;
static uint16 table[48][2];
static int stride,stepSide=-1,stepNumber;
static bool missing;
struct Channel{
    int id,offset,pitch,gain;
};
static Channel channels[4];
#if defined(VC_RAM) && defined(__XTENSA__)
extern bool canMix();
static void refill(){
    if(file&&canMix())update(keys,scratch.tiles);
}
#endif
static void stop(){
    if(file)fclose(file);
    file=nullptr;pendingEffect=0;stepSide=-1;
    memset(channels,0,sizeof channels);
}
static bool openBank(){
    for(int version:{2,1}){
        file=openData(version==2?"fx3d.bin":"effects.bin");
        stride=version==2?65536:16384;
        uint32 h;
        memset(table,0,sizeof table);
        if(bulkRead(file,&h,4,0)&&!memcmp(&h,version==2?"VFX2":"VFX1",4)&&
           bulkRead(file,table,version==2?sizeof table:136)&&
           !fseek(file,0,SEEK_END)&&ftell(file)==512+(version==2?48:34)*stride)return true;
        if(file)fclose(file);
        file=nullptr;
    }
    return false;
}
static void update(unsigned keys,uint8_t* buffer){
    if(!effectsOn||missing){stop();return;}
    int side=driver<0&&motion&&!jumpHeight&&!body.death?int(phase>=8):-1;
    if(side>=0&&side!=stepSide&&!pendingEffect)effect(42+(stepNumber++%5));
    stepSide=side;
    if(!file&&!openBank()){missing=true;stop();return;}
#if defined(VC_RAM) && defined(__XTENSA__)
    if(!canMix())return;
#endif
    const bool extended=stride==65536;
    int ids[4]={0,0,0,pendingEffect?pendingEffect:channels[3].id};
    int rates[4]={256,256,256,256},gains[4]={0,0,0,176};
    if(ids[3]>=42&&ids[3]<=46){
        if(!extended)ids[3]=42+(ids[3]&1);
        rates[3]=motion==2?274:252;
        gains[3]=crouched?52:motion==2?148:105;
    }
    if(driver>=0){
        int model=actors[driver].model,mode=rideKind(model);
        auto& h=spec(model);
        float v=fabsf(speed);
        bool throttle=(speed>=-.5f&&(keys&Gas))||(speed<=.5f&&(keys&Brake));
        int type=!extended?0:mode==1?16:h.mass>2300?4:h.maxSpeed>52?1:h.mass<1250?6:3;
        bool idle=!throttle&&v<(channels[0].id>=288?1.5f:.65f);
        ids[0]=mode==3?8:mode==2&&extended?315:idle?288+type:mode==1?284:268+type;
        float rev=mode==2?v/h.maxSpeed:box.gear?v*h.gears/(h.maxSpeed*box.gear):v/10.f;
        if(!idle&&mode!=3)rates[0]=clamp(int(175+150*rev+(throttle?34:0)-box.shift*205),166,382);
        gains[0]=throttle?133:idle?81:99;
        if(siren&&rideId(model)==10){ids[1]=27;gains[1]=142;}
        if((keys&Horn)&&rideId(model)!=10){ids[2]=1;gains[2]=134;}
        else if(mode<2&&(box.skid>.15f||(v>5&&((keys&Hand)||fabsf(box.slip)>3.6f)))){
            ids[2]=25;gains[2]=92;
        }
    }else if(Room::id<0&&!body.death){
        float near=18*18;
        for(int i=0;i<cars;i++){
            auto& car=actors[i];
            if(!car.active||car.parked||car.speed<=1)continue;
            float d=distance2(car,px,py);
            if(d<near){near=d;rates[0]=clamp(int(176+car.speed*4),180,320);}
        }
        if(near<18*18){ids[0]=268;gains[0]=int(73-4*sqrtf(near));}
    }
    if(!ids[1]&&patrol>=0&&patrol!=driver&&wanted&&Room::id<0&&actors[patrol].active&&!actors[patrol].wreck){
        float d=sqrtf(distance2(actors[patrol],px,py));
        if(d<55){ids[1]=27;gains[1]=int(135-2.4f*d);}
    }
    constexpr int n=1280;
    static_assert(2048+n*4<=sizeof prefetch->mesh);
    auto raw=reinterpret_cast<int8_t*>(buffer);
    auto samples=reinterpret_cast<int16*>(buffer+2048);
    memset(samples,0,n*4);
    Channel next[4];
    int lengths[4]={};
    bool playing=false;
    for(int j=0;j<4;j++){
        auto& ch=next[j];ch=channels[j];
        bool once=j==3;
        if(ids[j]!=ch.id||(once&&pendingEffect))ch={ids[j],0,rates[j],0};
        if(!ch.id)continue;
        int k=0;
        while(k<48&&table[k][0]!=ch.id)k++;
        if(k==48||table[k][1]<128||table[k][1]>stride){ch={};continue;}
        int len=lengths[j]=table[k][1],start=ch.offset>>8;
        int base=512+k*stride;
        ch.pitch+=clamp(rates[j]-ch.pitch,-24,24);
        int bytes=2+(((ch.offset&255)+(n-1)*ch.pitch)>>8);
        int first=min(bytes,len-start);
        if(!bulkRead(file,raw,first,base+start)){stop();return;}
        if(bytes>first){
            int rest=bytes-first;
            if(once)memset(raw+first,0,rest);
            else if(rest>len||!bulkRead(file,raw+first,rest,base)){stop();return;}
        }
        playing=true;
        for(int i=0,q=ch.offset&255;i<n;i++,q+=ch.pitch){
            int a=q>>8,frac=q&255;
            int value=raw[a]*256+(raw[a+1]-raw[a])*frac;
            int gain=ch.gain+((gains[j]-ch.gain)*min(i,128)>>7);
            int mixed=samples[2*i]+((value*gain)>>8);
            samples[2*i]=samples[2*i+1]=int16(clamp(mixed,-32767,32767));
        }
        ch.gain=gains[j];
    }
    int accepted=playing?effectSamples(samples,n):n;
    if(!accepted)return;
    pendingEffect=0;
    for(int j=0;j<4;j++){
        auto ch=next[j];
        if(ch.id){
            ch.offset+=accepted*ch.pitch;
            if(ch.offset>=lengths[j]*256){
                if(j==3)ch={};
                else ch.offset-=lengths[j]*256;
            }
        }
        channels[j]=ch;
    }
}
}
