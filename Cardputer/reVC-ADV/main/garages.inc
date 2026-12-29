// Use the original parallelogram's diagonal midpoint. The exterior approach
// remains usable where there is no navigable interior on the height grid.
static bool sprayShop(float x,float y){
    for(int i=0;i<garageCount;i++)if(garages[i].kind==5){
        auto p=garages[i].coords;
        if(sq(x-(p[3]+p[5])*.5f)+sq(y-(p[4]+p[6])*.5f)<14*14)return true;
    }
    return false;
}
static bool garageAction(unsigned pressed){
    if(stage==Respray||fabsf(speed)>1)return false;
    if(driver>=0&&sprayShop(px,py)&&rideKind(actors[driver].model)<2){
        if(!(pressed&Collect)){
            if(noticeTime<=0){message("Z  PAY N SPRAY  100 USD");noticeTime=.6f;}
            return false;
        }
        if(score<100){message("NOT ENOUGH CASH");return true;}
        auto& car=actors[driver];
        constexpr int colors[]={0x43f9,0xcac8,0xdec7,0xbdf7,0x2aef,0xfacc};
        score-=100;expenses+=100;fees+=100;
        car.paint=colors[fees/100%6];car.hits=0;clearWanted();
        checkpoint();message("CAR REPAIRED  WANTED CLEARED");return true;
    }
    for(int i=0;i<pickCount;i++){
        auto& p=pickups[i];
        if(p.kind!=-3||p.model<8||p.model>14||!found(i)||
           sq(px-p.pos.x)+sq(py-p.pos.y)>12*12||fabsf(foot-p.pos.z)>4)continue;
        auto& slot=parkedAt[p.model-8];
        if(driver<0&&!slot)continue;
        if(!(pressed&Collect)){
            if(noticeTime<=0){message(driver>=0?"Z  STORE VEHICLE":"Z  GET VEHICLE");noticeTime=.6f;}
            continue;
        }
        if(driver>=0){
            int k=driver,m=actors[k].model;
            if(slot||rideKind(m)>1||(!k&&reservedCar)||passenger.active){
                message(slot?"GARAGE FULL":"CANNOT STORE VEHICLE");return true;
            }
            useCar();
            if(driver>=0){message("LEAVE SPACE BY THE CAR");return true;}
            slot=1+catalogId(m);
            actors[k].active=false;message("VEHICLE STORED");
        }else{
            int m=slot-1;
            if(m<fixedCars){
                float x=px+3*sinf(yaw),y=py+3*cosf(yaw);
                int h=elevation(x,y);
                if(h==noFloor||fabsf(h/32.f-foot)>1){message("TURN TOWARDS THE ROAD");return true;}
                actors[1]=place({x,y,h/32.f},m,yaw);
            }else if(!spawnVehicle(m-fixedCars)){message("NO SPACE");return true;}
            slot=0;message("VEHICLE READY");
        }
        checkpoint();return true;
    }
    return false;
}
