// Optional, timed vehicle work. The story stays at its current checkpoint.
namespace Work {
enum Kind{None,Taxi,Medic,Fire,Police,Pizza,Chopper,IceCream,Trial};
static Kind job;
static int phase,level,serviceCar;
static float seconds,effort;
static Target destination;
static uint16 gates,fee,prize;
static const char* const names[]={"TERMINAL VELOCITY","OCEAN DRIVE","BORDER RUN","CAPITAL CRUISE",
    "TOUR","VICE CITY ENDURANCE","TRIAL BY DIRT","TEST TRACK","PCJ PLAYGROUND","CONE CRAZY",
    "RC RAIDER","RC BANDIT","RC BARON","CHECKPOINT CHARLIE"};
static const char* title(){
    switch(job){
    case Taxi:return phase?"TAXI  DROP OFF":"TAXI  PICK UP";
    case Medic:return phase?"HOSPITAL":"PARAMEDIC";
    case Fire:return "FIRE  HOLD E";
    case Police:return "VIGILANTE  E";
    case Chopper:return foot<destination.z-12?"J ASCEND":foot>destination.z+12?"SPACE DOWN":"CHOPPER";
    case IceCream:return "DISTRIBUTION H";
    case Trial:return names[phase];
    default:return "PIZZA  E";
    }
}
static Kind vehicle(int model){
    if(taxiModel(rideId(model)))return Taxi;
    switch(rideId(model)){
    case 24:return Medic;
    case 17:return Fire;
    case 0:case 10:case 25:case 31:case 61:case 70:case 87:case 89:return Police;
    case 75:return Pizza;
    case 88:case 90:case 91:case 92:return Chopper;
    case 30:return IceCream;
    default:return Trial;
    }
}
static void cancel(const char* reason){
    job=None;message(reason);
}
static void target(){
    float best=1e10f;
    int start=-1;
    if(job==Trial){
        auto f=openData("events.bin");
        uint16 h[5];int16 point[3];
        int offset=phase*1536;
        bool ok=bulkRead(f,h,10,offset)&&!memcmp(h,"VCR1",4)&&h[2]>=2&&h[2]<=120&&level<=h[2]&&
            bulkRead(f,point,6,offset+512+6*(level-1));
        if(f)fclose(f);
        if(!ok){cancel("CHECK EVENTS BIN");return;}
        gates=h[2];fee=h[3];prize=h[4];
        destination={point[0]+.5f,point[1]+.5f,float(point[2])};
        if(level==1){
            seconds=3600;
            static char line[36];
            snprintf(line,sizeof line,"ENTRY %d  PRIZE %d USD",fee,prize);
            message(line);
        }
        return;
    }else if(job==Chopper){
        if(level==1){
            for(int i=0;i<4;i++){
                auto p=heliRoute[heliStart[i]];
                float d=sq(p[0]-px)+sq(p[1]-py);
                if(d<best){phase=i;best=d;}
            }
            seconds=90+sqrtf(best)*.22f+(heliStart[phase+1]-heliStart[phase])*15;
        }
        auto p=heliRoute[heliStart[phase]+level-1];
        destination={float(p[0]),float(p[1]),float(p[2])};
        return;
    }else if(job==Medic&&phase){
        for(int i=0;i<numRestarts[0];i++){
            auto p=restarts[0][i].pos;float d=sq(p[0]-px)+sq(p[1]-py);
            if(d<best){best=d;destination={p[0],p[1],p[2]};}
        }
    }else{
        // Pick a nearby road then follow directed IPL edges out of sight.
        for(int k=0;k<cars;k++){
            auto& a=actors[k];
            if(!a.active||a.parked||a.to==a.from)continue;
            float d=distance2(a,px,py);
            if(d<best){best=d;start=a.to;}
        }
        if(start<0||best>100*100){
            for(int i=0;i<carNodes;i++){
                auto p=nodes[i];float d=sq(p.x/8.f-px)+sq(p.y/8.f-py);
                if(d<best&&!closed(i)){best=d;start=i;}
            }
        }
        best=0;
        for(int j=0,last=-1;start>=0&&j<35;j++){
            auto p=nodes[start];float x=p.x/8.f,y=p.y/8.f,d=sq(x-px)+sq(y-py);
            if(d>best){best=d;destination={x,y,p.z/8.f};}
            if(d>sq(phase?330.f:130.f+5*level))break;
            int next=nextNode(start,last);last=start;start=next;
        }
        if(best<25*25){cancel("NO ROAD  TRY AGAIN");return;}
    }
    seconds=70+sqrtf(best)*.45f;effort=0;
}
static bool available(){
    return stage==Hotel||stage==Chapters::finish||stage==Ken||stage==Ken2||
           stage==Ken3||stage==Ken4||stage==Cortez1||stage==Cortez2||stage==Cortez3||
           (stage>=Passed&&Chapters::r.task==Chapters::Meet);
}
static bool update(unsigned keys,unsigned pressed,float dt){
    if(pressed&Job){
        if(job){cancel("JOB CANCELLED");return true;}
        if(driver<0||!available()){
            message("USE SERVICE CAR BETWEEN MISSIONS");return true;
        }
        job=vehicle(actors[driver].model);
        serviceCar=driver;phase=0;level=1;
        if(job==Trial){
            int id=rideId(actors[driver].model);
            phase=id==72?6:id==12?7:id==71?8:id==39?9:id==97||id==98?10:id==95?11:id==96?12:
                rideKind(actors[driver].model)==2?13:0;
        }
        target();
        return true;
    }
    if(!job)return false;
    if(driver!=serviceCar||(seconds-=dt)<=0){cancel("JOB FAILED");return true;}
    float d=sq(destination.x-px)+sq(destination.y-py);
    if(job==Trial){
        if(level==1&&phase<6&&(pressed&(PrevWeapon|NextWeapon))){
            phase=(phase+(pressed&NextWeapon?1:5))%6;target();return true;
        }
        if(d>sq(phase==13?4.f:phase==9?6.f:13.f))return true;
        if(level==1){
            if(score<fee){cancel("NOT ENOUGH CASH");return true;}
            score-=fee;expenses+=fee;fees+=fee;
            seconds=60+gates*(phase==13?22:phase==9?7:16);
            message("GO");if(fee)checkpoint();
        }
        if(level<gates){level++;target();return true;}
        wonTrials|=1u<<phase;
    }else if(job==Chopper){
        if(d>14*14||fabsf(foot-destination.z)>12)return true;
        if(heliStart[phase]+level<heliStart[phase+1]){level++;target();return true;}
        achievements|=1<<phase;
    }else if(job==IceCream){
        if(d>12*12||fabsf(speed)>1||!(pressed&Horn))return true;
        if(wanted&&level%5==0)crime(1);
    }else if(job==Police){
        if(d>25*25||!(keys&Action))return true;
        if(shotFlash<=0){shotFlash=.32f;effect(54);effort++;}
        if(effort<4)return true;
    }else if(job==Fire){
        if(d>14*14||!(keys&Action)||fabsf(speed)>3)return true;
        effort+=dt;if(effort<2.5f)return true;
    }else if(job==Pizza){
        if(d>10*10||!(pressed&Action))return true;
    }else{
        if(d>sq(phase&&job==Medic?22.f:8.f)||fabsf(speed)>1)return true;
        if(!phase){phase=1;target();return true;}
    }
    int reward=min(0xffffff-streetMoney,job==Trial?int(prize):job==Chopper?100:job==IceCream?10:(job==Taxi?50:job==Pizza?30:100)*level+int(seconds));
    if(level==12&&job==Pizza){achievements|=16;health=maxHealth();}
    if(level==12&&job==Police){achievements|=32;armour=maxArmour();}
    if(level==12&&job==Fire)achievements|=128;
    if(level==12&&job==Medic)medicDone=true;
    if(level==50&&job==IceCream)iceDone=true;
    bool unlock=job==Taxi&&taxiFares<100&&++taxiFares==100;
    score+=reward;streetMoney+=reward;completedJobs++;checkpoint();
    if(unlock){cancel("100 FARES  H TAXI JUMP");return true;}
    if(level==12&&job==Medic){cancel("PARAMEDIC PASSED  FASTER SPRINT");return true;}
    if(level==12&&job==Fire){cancel("FIREFIGHTER PASSED  FIREPROOF");return true;}
    if(job==Chopper||job==Trial||level==(job==IceCream?50:12)){cancel("JOB COMPLETE");return true;}
    static char line[36];snprintf(line,sizeof line,"LEVEL %d PASSED  %d USD",level,reward);
    message(line);level++;phase=0;target();return true;
}
}
