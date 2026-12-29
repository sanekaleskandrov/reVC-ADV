static void streetAward(int amount){
    amount=min(0xffffff-streetMoney,amount);
    score+=amount;streetMoney+=amount;checkpoint();
}
static void Stunt::reward(int i){
    stats.jumps[i/32]|=1u<<(i%32);
    streetAward(jumpCount()==36?10000:jumpCount()*100);
    message(jumpCount()==36?"ALL UNIQUE JUMPS":"UNIQUE STUNT BONUS");
}
static bool ownsAutos(){
    for(int i=0;i<pickCount;i++)if(pickups[i].kind==-3&&pickups[i].model==1)return found(i);
    return false;
}
static float holdTime;
static int clerk=-1;
static bool activities(unsigned keys,unsigned pressed,float dt){
    static char prompt[40];
    if(Work::job||Ramp::current>=0||!Work::available()){holdTime=0;return false;}
    auto near=[](StreetPos p,float radius){return sq(px-p.x-.5f)+sq(py-p.y-.5f)<sq(radius);};
    if(near(importBay,14)&&ownsAutos()&&fabsf(speed)<1){
        int first=listCount()*6;
        if(driver>=0&&first<24){
            int m=actors[driver].model;
            int model=catalogId(m);
            if(model==fixedCars+70)model=fixedCars+23;
            int next=-1;
            for(int i=first;i<first+6;i++){
                if(stats.imports&(1u<<i))continue;
                if(next<0||imports[i].model==model)next=i;
            }
            if(next>=0){
                if(imports[next].model==model){
                    if(pressed&Collect){
                        actors[driver].active=false;driver=-1;speed=0;
                        stats.imports|=1u<<next;
                        bool complete=listCount()*6!=first;
                        streetAward(IMPORT_REWARD+(complete?IMPORT_ALLCARS_REWARD:0));
                        message(complete?"LIST COMPLETE  H FOR REWARD CAR":"DELIVERED  500 USD");
                        return true;
                    }
                    if(noticeTime<=0){message("Z  DELIVER TO SUNSHINE AUTOS");noticeTime=.5f;}
                }else if(noticeTime<=0){
                    snprintf(prompt,sizeof prompt,"LIST %d  NEED %s",1+first/6,imports[next].name);
                    message(prompt);noticeTime=.5f;
                }
            }
        }else if(driver<0&&first){
            constexpr int prize[]={56,6,65,64};
            static unsigned index;
            if(pressed&Horn){
                if(spawnVehicle(prize[index%listCount()])){index++;message("SUNSHINE AUTOS  REWARD CAR");}
                else message("TURN TOWARDS THE ROAD");
                return true;
            }
            if(noticeTime<=0){message("H  SUNSHINE AUTOS REWARD");noticeTime=.5f;}
        }
    }
    if(driver>=0){holdTime=0;return false;}
    if(hiddenCount>=10){
        constexpr StreetPos caches[]={{-315,-551},{223,-1276},{-819,1367}};
        for(auto p:caches)if(near(p,18)){
            if(pressed&Horn){
                armour=maxArmour();
                constexpr int w[]={11,17,30,28,32,29},amount[]={1,24,60,28,500,8};
                for(int i=0;i<6&&hiddenCount>=20+i*10;i++)
                    if(bullets[w[i]]<amount[i])weapon(258+w[i],amount[i]-bullets[w[i]]);
                checkpoint();message("PACKAGE REWARDS COLLECTED");return true;
            }
            if(noticeTime<=0){message("H  PACKAGE REWARDS");noticeTime=.5f;}
        }
        constexpr StreetPos vehicleSpot[]={{-373,-596},{-1485,1171},{-1503,1202}};
        constexpr int vehicle[]={92,0,87};
        for(int i=0;i<3;i++)if(hiddenCount>=80+i*10&&near(vehicleSpot[i],40)){
            if(pressed&Horn){
                message(spawnVehicle(vehicle[i])?"REWARD VEHICLE READY":"TURN TOWARDS THE ROAD");return true;
            }
            if(noticeTime<=0){message("H  PACKAGE VEHICLE");noticeTime=.5f;}
        }
    }
    for(auto p:foodStops)if(near(p,5)&&health<100){
        if(pressed&Collect){
            int price=min(100-health,score);
            if(price>0){health+=price;score-=price;expenses+=price;fees+=price;checkpoint();message("FOOD  HEALTH RESTORED");}
            else message("NOT ENOUGH CASH");
            return true;
        }
        if(noticeTime<=0){message("Z  FOOD  1 USD PER HP");noticeTime=.5f;}
    }
    if(equipped>=16)for(int i=0;i<12;i++){
        if((stats.shops&(1u<<i))||!near(shopkeepers[i],6))continue;
        if(i!=clerk){clerk=i;holdTime=0;}
        if(keys&Action){
            holdTime+=dt;
            if(holdTime>=3){
                stats.shops|=1u<<i;holdTime=0;if(wanted)crime(2);streetAward(1000);message("STORE ROBBED  1000 USD");
            }else{
                snprintf(prompt,sizeof prompt,"HOLD E  %d",3-int(holdTime));message(prompt);noticeTime=.25f;
            }
            return true;
        }
        if(noticeTime<=0){message("HOLD E  ROB STORE");noticeTime=.5f;}
    }
    holdTime=0;return false;
}
