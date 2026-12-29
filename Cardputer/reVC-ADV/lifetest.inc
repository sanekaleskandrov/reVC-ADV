static int lifeTest(){
    auto verify=[](bool pass,int line){
        if(!pass){printf("FAIL life at line %d: %s\n",line,gameStatus());exit(231);}
    };
#define EXPECT_LIFE(e) verify(bool(e),__LINE__)
    EXPECT_LIFE(ready&&Life::enabled&&fullCrowd);
    uint8_t bytes[1536];
    for(int id=0;id<132*512;id++){
        EXPECT_LIFE(readSprite(bytes,id));
        EXPECT_LIFE(bytes[0]>=6&&bytes[0]<=26&&bytes[1]>=12&&bytes[1]<=26);
        int n=0;
        for(int i=32;i<128;i+=2){EXPECT_LIFE(bytes[i]+bytes[i+1]<=32);n+=bytes[i+1];}
        EXPECT_LIFE(n>=45&&n<=768);
    }
    for(int i=0;i<13;i++){
        EXPECT_LIFE(outfit(i));
        for(int j=0;j<160;j++){
            EXPECT_LIFE(bulkRead(peopleFile,&skinFrame,24+6*vertices,34605056+8192*(160*i+j)));
            for(int r=0;r<3;r++)for(int s=0;s<=r;s++){
                int dot=0;
                for(int k=0;k<3;k++){
                    EXPECT_LIFE(abs(skinFrame.hand[4*r+k])<=4097);
                    dot+=skinFrame.hand[4*r+k]*skinFrame.hand[4*s+k];
                }
                EXPECT_LIFE(abs(dot-(r==s?4096*4096:0))<16778);
            }
            int height=0;
            for(int v=0;v<vertices;v++){
                for(int q:pose[v])EXPECT_LIFE(abs(q)<12288);
                height=max(height,int(pose[v][2]));
            }
            EXPECT_LIFE(height>3200);
        }
    }
    EXPECT_LIFE(outfit(0));lastPose=-1;
    puts("PASS 67584 directional frames, 2080 player poses and hand transforms");
    auto start=[](){
        restartStage(Hotel);script.hour=12;weather=0;
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        spawnTimer=60;damageDelay=0;equipped=0;fastMode=true;
    };
    auto person=[](int model,float x,float y,float angle=0.f){
        Actor a=place({px+x,py+y,foot},model,angle);
        a.parked=false;a.from=4325;a.to=4324;a.speed=1.35f;
        return a;
    };
    auto& a=actors[cars];auto& b=actors[cars+1];
    start();
    a=person(Ped::wmyst,-2.5f,2,1.57f);b=person(Ped::bfyst,-1.02f,2,-1.57f);
    Life::chat(a,cars,b,cars+1);
    for(int j=0;j<12;j++)tick(0,.1f);
    EXPECT_LIFE(a.anim==Life::Talk&&b.anim==Life::Idle);
    shot("conversation.rgb");
    for(int j=0;j<12;j++)storyTick(0,.1f);
    EXPECT_LIFE(b.anim==Life::Talk&&a.anim==Life::Idle);
    Life::alarm(px,py-2,foot,Life::Gun);
    EXPECT_LIFE(a.anim==Life::Cower&&b.anim==Life::Cower);
    for(int j=0;j<5;j++){
        Life::alarm(px,py-2,foot,Life::Gun);
        tick(0,.1f);
    }
    EXPECT_LIFE(a.clock>=.49f);
    shot("cower.rgb");
    float d=distance2(a,px,py);
    for(int j=0;j<10;j++)storyTick(0,.1f);
    EXPECT_LIFE(a.state==Life::Flee&&distance2(a,px,py)>d);
    for(int j=0;j<60;j++)storyTick(0,.1f);
    EXPECT_LIFE(a.state==Life::Wander&&a.anim==Life::Walk);
    start();a=person(Ped::hmybe,1,1);
    civilians(Action,.05f);
    EXPECT_LIFE(a.state==Life::Confront&&a.anim==Life::Hit);
    for(int j=0;j<8;j++)storyTick(0,.1f);
    EXPECT_LIFE(a.anim==Life::Swing&&health==100);
    for(int j=0;j<4;j++)storyTick(0,.1f);
    EXPECT_LIFE(health<100&&body.hit>0);
    start();a=person(Ped::hmybe,1,1);
    civilians(Action,.05f);
    for(int j=0;j<8;j++)storyTick(0,.1f);
    a.x=px+4;
    for(int j=0;j<5;j++)storyTick(0,.1f);
    EXPECT_LIFE(health==100);
    start();a=person(Ped::wmyst,0,1.3f);
    civilians(Action,.05f);
    EXPECT_LIFE(a.state==Life::Flee&&a.anim==Life::Hit);
    start();a=person(Ped::wmyst,1,3);
    Life::alarm(px+8,py,foot,Life::Explosion);EXPECT_LIFE(a.state==Life::Flee);
    Life::alarm(px+28,py,foot,Life::Explosion);EXPECT_LIFE(a.state==Life::Watch);
    start();a=person(Ped::wmyst,0,1.3f,3.14159f);
    Life::nearby(a,cars,a.angle);EXPECT_LIFE(a.turn>0);
    float z=foot;EXPECT_LIFE(!Life::canWalk(px,py,foot+3,z));
    start();a=person(Ped::bfyst,.25f,5);
    actors[0]=place({px,py,foot},0);driver=0;speed=10;
    updateActors(.1f);EXPECT_LIFE(a.state==Life::Dodge&&a.x>px+.5f);
    start();a=person(Ped::bfyst,-.25f,4);
    actors[0]=place({px,py,foot},0);driver=0;speed=0;
    walk(Horn,.1f);EXPECT_LIFE(a.state==Life::Dodge&&a.x<px-.5f);
    start();auto& car=actors[1];car=place({px+5,py,foot},0);car.parked=false;
    eject(car,-1.57f,3,false);auto& owner=thrown[(ejectIndex-1)%2];
    for(int j=0;j<18;j++)updateActors(.1f);
    EXPECT_LIFE(owner.active&&!owner.down&&owner.anim==Life::Rise);
    for(int j=0;j<15;j++)updateActors(.1f);
    EXPECT_LIFE(owner.active&&owner.anim==Life::Run);
    start();car=place({88.1f,-848.6f,foot},0,.78f);
    car.parked=false;car.from=784;car.to=783;car.speed=5;
    a=place({car.x+3.5f,car.y+3.5f,foot},Ped::wmyst);
    updateActors(.1f);EXPECT_LIFE(car.speed<5&&car.action>0);
    for(int j=0;j<30;j++)updateActors(.1f);
    EXPECT_LIFE(car.speed==0&&distance2(a,car.x,car.y)>4&&car.rest>0);
    a.active=false;updateActors(.1f);EXPECT_LIFE(car.speed>0);
    puts("PASS traffic braking, horn, restart and sustained gunfire");
    puts("PASS conversations, shock, retreat, recovery, counterattack, evasion, horn and ejected driver");
    start();
    tick(0,.01f);
    int16 before[1294][3],transition[1294][3];
    memcpy(before,pose,vertices*6);
    tick(Gas,.06f);EXPECT_LIFE(lastPose>=216&&lastPose<220&&betweenPoses);
    memcpy(transition,pose,vertices*6);
    EXPECT_LIFE(readPose()&&!betweenPoses);
    for(int i=0;i<vertices;i++)for(int j=0;j<3;j++)
        EXPECT_LIFE(transition[i][j]==(before[i][j]+pose[i][j])/2);
    for(int j=0;j<14;j++)tick(Gas|Hand,.08f);
    EXPECT_LIFE(lastPose>=260&&lastPose<272);shot("stride.rgb");
    tick(0,.05f);EXPECT_LIFE(lastPose>=220&&lastPose<236);
    for(int j=0;j<10;j++)tick(Brake,.05f);
    EXPECT_LIFE(lastPose>=236&&lastPose<248);
    start();body.running=5;motion=2;phase=9;
    tick(0,.05f);EXPECT_LIFE(lastPose>=228&&lastPose<236);
    for(int j=0;j<8;j++)storyTick(0,.1f);
    EXPECT_LIFE(readPose()&&lastPose>=272&&lastPose<280);
    for(int j=0;j<78;j++)storyTick(0,.1f);
    EXPECT_LIFE(readPose()&&lastPose>=280&&lastPose<296);
    start();equipped=22;tick(0,.05f);EXPECT_LIFE(lastPose>=320&&lastPose<328&&heldModel==22);
    tick(Gas,.12f);EXPECT_LIFE(lastPose>=328&&lastPose<340);shot("armedwalk.rgb");
    fastMode=false;tick(Gas|Hand,.1f);EXPECT_LIFE(lastPose>=340&&lastPose<352);
    start();
    for(int k=0;k<3;k++){
        tick(Action,.05f);EXPECT_LIFE(body.combo==k);
        if(k)EXPECT_LIFE(lastPose>=288+8*k&&lastPose<296+8*k);
        for(int j=0;j<6;j++)storyTick(0,.1f);
    }
    puts("PASS starts, sprint, stop, reverse, 3 punches, weapon locomotion, both rendering modes");
    restartStage(Hotel);
    int total=0,moved=0,chat=0;
    for(int j=0;j<600;j++){
        Actor prev[pedSlots];copy_n(actors+cars,pedSlots,prev);
        updateActors(.1f);
        for(int i=0;i<pedSlots;i++){
            auto& p=actors[cars+i];
            if(!p.active||!prev[i].active)continue;
            float dist=distance2(p,prev[i].x,prev[i].y);
            EXPECT_LIFE(isfinite(dist)&&dist<.36f&&p.from>=carNodes&&p.to>=carNodes);
            total++;moved+=dist>.0001f;chat+=p.state==Life::Chat;
        }
    }
    printf("60 s traffic: %d / %d pedestrian ticks moving; %d talking/listening\n",moved,total,chat);
    EXPECT_LIFE(total>=4000&&moved>total*.68f&&chat>0&&ready);
    int sites=0,updates=0,retreat=0;
    for(int node=carNodes;node<nodeCount;node+=37){
        auto p=nodes[node];
        if(closed(node)||p.z<48||!loadCell(cellFor(p.x/8.f,p.y/8.f)))continue;
        px=p.x/8.f;py=p.y/8.f;
        int h=elevation(px,py);
        if(h==noFloor||fabsf(p.z/8.f-h/32.f)>1)continue;
        foot=h/32.f;
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        populate(true);sites++;
        for(int i=0;i<180;i++){
            if(i==63)Life::alarm(px,py,foot,Life::Gun);
            Actor old[pedSlots];
            copy_n(actors+cars,pedSlots,old);
            updateActors(.1f);
            for(int j=0;j<pedSlots;j++){
                auto& walker=actors[cars+j];
                if(!walker.active||!old[j].active)continue;
                float d=distance2(walker,old[j].x,old[j].y);
                EXPECT_LIFE(isfinite(d)&&d<=.36f&&walker.to>=carNodes&&walker.to<nodeCount);
                EXPECT_LIFE(unsigned(Life::frame(walker))<64&&ready);
                updates++;retreat+=walker.state==Life::Flee;
            }
        }
    }
    EXPECT_LIFE(sites>100&&updates>200000&&retreat>10000);
    printf("PASS %d street locations, %d pedestrian updates, %d fleeing\n",sites,updates,retreat);
#undef EXPECT_LIFE
    return 0;
}
