// Same deterministic scenario in the PC harness and the USB test image.
// Run only between missions. No save command, checkpoint or player death.
static int roadTest(){
    Voice::stop();held=0;
    restartStage(Hotel);
    if(!ready)return 1;
    fill_n(actors,ARRAY_SIZE(actors),Actor{});
    spawnTimer=50;
    auto& car=actors[0];
    auto& other=actors[3];
    driver=0;speed=22;box={};
    car=place({px,py,foot},0);
    other=place({px,py+4.7f,foot},0);other.parked=false;
    if(!impactCar(car,other,px,py+.1f,0,1))return 2;
    for(int i=0;i<24;i++){
        updateActors(.05f);
        if(!streetLife(.05f)||!ready||!other.active||other.parked||
           other.wreck||firstKill||wanted||patrol>=0)return 3;
    }
    if(other.stun||thrown[0].active)return 4;
    restartStage(Hotel);
    fill_n(actors,ARRAY_SIZE(actors),Actor{});
    spawnTimer=50;
    for(int i=0;i<2;i++){
        auto& victim=actors[cars+i];
        victim=place({px,py+12,foot},1);
        Ordnance::launch(29,&victim);Ordnance::update(2);
        if(!victim.down||wanted!=i||firstKill!=(i==0))return 5+i;
        if(!streetLife(.05f)||!ready||(patrol>=0)!=(i==1))return 7+i;
    }
    return 0;
}
