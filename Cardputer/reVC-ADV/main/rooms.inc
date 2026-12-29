namespace Room {
static bool approach(float previousX){
    if(driver>=0||jumpHeight||Work::job||Ramp::current>=0||!Work::available()||
       fabsf(foot-11)>.65f||sq(px-threshold)+sq(py+1277.5f)>14*14){
        if(lobby)releaseLobby();
        return false;
    }
    bool loaded=preloadLobby();
    if(px>=threshold||px<226||fabsf(py+1277.5f)>.85f||px>=previousX)return false;
    if(!loaded){
        // Hold the sill only if a fast approach outran the incremental read.
        if(lobby&&previousX>=threshold)px=threshold;
        return false;
    }
    outsideX=threshold+.25f;outsideY=py;outsideZ=11;
    x=px-219;y=py+1283;foot=11;heading=yaw;id=0;noticeTime=0;zoom=0;
    return true;
}
static int nearest(){
    int which=-1;float best=64;
    for(int i=0;i<int(ARRAY_SIZE(doors));i++){
        float distance=sq(px-doors[i].x-.5f)+sq(py-doors[i].y-.5f);
        if(distance<best){best=distance;which=i;}
    }
    return which;
}
static bool linked(int i){
    return unsigned(i)<ARRAY_SIZE(doors)&&doors[id].x==doors[i].x&&doors[id].y==doors[i].y;
}
static const char* hint(){
    if(id==13)return "Y  SHOOTING RANGE";
    if(id==0||id==1||id==4||id==5)return "G NEXT ROOM   Z CHANGE CLOTHES";
    if(id==7||id==8||id==10)return "Z FOOD   1 USD PER HP";
    if(id>=18)return "G  NEXT ARENA";
    return "P  SAVE CHECKPOINT";
}
static int aim(int lane){
    return 111+int(74*sinf(seconds*(1.15f+.32f*lane)+lane*2.1f+target*.73f));
}
static void update(unsigned keys,unsigned pressed,float dt){
    if(id<0){
        int i=nearest();
        if(driver>=0||jumpHeight||Work::job||Ramp::current>=0||!Work::available())message("ENTER ON FOOT BETWEEN MISSIONS");
        else if(i<0)message("NO DOOR NEARBY  ESC MAP G");
        else if(!enter(i))message("CHECK ROOMS BIN");
        else noticeTime=0;
        return;
    }
    if(pressed&DoorKey){close();noticeTime=0;return;}
    advanceClock(dt,pressed&TimeKey);noticeTime-=dt;
    shotFlash=max(0.f,shotFlash-dt);punch=max(0.f,punch-dt);
    if(reloadTime>0&&(reloadTime-=dt)<=0)magazine();
    if(id==13&&(pressed&Job)&&seconds<=0)startRange();
    if(seconds>0){
        cursor=clamp(cursor+dt*110*(!!(keys&Right)-!!(keys&Left)),28.f,195.f);
        if((keys&Action)&&shotFlash<=0){
            shotFlash=.25f;gunSound(16);shots--;
            for(int i=2;i>=0;i--)if(fabsf(cursor-aim(i))<=5){
                points+=i+1;target++;break;
            }
        }
        if((seconds-=dt)<=0||!shots||points>=45){
            seconds=0;
            if(stage==205&&points>=45){Chapters::qualified=true;close();shotFlash=0;}
            else if(points>=45){achievements|=64;streetAward(500);message("RANGE PASSED  FAST RELOAD  500 USD");}
            else message("RANGE FAILED  Y RETRY");
        }
        return;
    }
    if((pressed&NextWeapon)&&(linked(id+1)||linked(id-1))){
        int next=id+1;
        if(!linked(next)){next=id;while(linked(next-1))next--;}
        if(!enter(next))message("CHECK ROOMS BIN");
        return;
    }
    if(pressed&Collect){
        if(id==0||id==1||id==4||id==5)outfit((outfitId+1)%3);
        if(id==7||id==8||id==10){
            int cost=max(0,min(100-health,score));
            if(cost){health+=cost;score-=cost;expenses+=cost;fees+=cost;checkpoint();message("FOOD  HEALTH RESTORED");}
            else message(health>=100?"FULL HEALTH":"NOT ENOUGH CASH");
        }
    }
    crouched=keys&Duck;
    body.land=max(0.f,body.land-dt);
    body.hit=max(0.f,body.hit-dt);
    yaw+=dt*1.9f*(!!(keys&Right)-!!(keys&Left));
    int dir=!!(keys&Gas)-!!(keys&Brake);
    float oldX=x,oldY=y;
    int clip=dir?((keys&(Hand|RunKey))&&!crouched?2:1):0;
    for(int k=0;k<5;k++){
        body.accelerate(dir,clip,crouched,false,dt/5);
        float u=x+body.vx*dt/5,v=y+body.vy*dt/5;
        if(clear(u,y))x=u;else body.vx=0;
        if(clear(x,v))y=v;else body.vy=0;
        if(lobby){
            px=219+x;py=-1283+y;
            if(px>=threshold&&fabsf(py+1277.5f)<.95f){
                id=-1;noticeTime=0;return;
            }
        }
    }
    if(oldX==x&&oldY==y)clip=0;
    strideTick(dir,clip,dt);
    float travel=hypotf(x-oldX,y-oldY);
    phase=fmodf(phase+16+(clip?travel*(clip==1?6.73f:5.f)*(dir<0&&!Life::enabled?-1:1):6.4f*dt),16.f);
}
}
