#include "main/game.cpp"
void shot(const char* path){
    auto fp=fopen(path,"wb");if(!fp)abort();
    fwrite(screen,1,sizeof screen,fp);fclose(fp);
}
#include "lifetest.inc"
int main(int argc,char** argv){
    originalItems=argc==2&&!strcmp(argv[1],"pickups");
    if(argc==1){findData();loading(65);shot("loading.rgb");}
    tick(0,0);
    int waits=0;
    while(script.waiting&&waits<10){tick(0,.033f);waits++;}
    if(ready&&stage==Hotel){
        if(pageIndex!=0)return 59;
        tick(Hand,0);tick(0,0);
    }
    printf("Waits %d, path length %.2f, bound objects %d\n",waits,path.total,path.used);
    printf("Spawn %.2f %.2f %.2f time %d:%02d loaded %d\n",script.spawn[0],script.spawn[1],script.spawn[2],script.hour,script.minute,loaded);
    if(error)printf("Boot error: %s\n",error);
    if(argc==2&&!strcmp(argv[1],"life"))return lifeTest();
    if(argc==2&&!strcmp(argv[1],"fallback")){
        if(!ready||Life::enabled||!fullCrowd)return 232;
        tick(Gas,.075f);
        return ready&&lastPose>=0&&lastPose<64?0:233;
    }
    if(argc==2&&!strcmp(argv[1],"core")){
        if(!ready||error)return 240;
        using namespace Core;
        if(memcmp(&vehicles.handling,Source::handling,sizeof vehicles.handling)||
           memcmp(&vehicles.wheels,Source::wheelSets,sizeof vehicles.wheels)||
           memcmp(&vehicles.lamps,Source::lamps,sizeof vehicles.lamps)||
           memcmp(&vehicles.paint,Source::paintTextures,sizeof vehicles.paint)||
           memcmp(spots,Source::parking,sizeof spots)||
           memcmp(mesh.points,Source::bodiesPts,sizeof mesh.points))return 241;
        for(int m=0;m<5;m++)for(int k=carOffsets[m];k<carOffsets[m+1];k++){
            auto a=Source::bodies[k];auto b=mesh.triangles[k];int base=mesh.base[m];
            if(a.a!=base+b.a||a.b!=base+b.b||a.c!=base+b.c||a.light!=b.light||a.tile!=b.tile)return 241;
        }
        if(!block(&menuArt,sizeof menuArt,menuSector,menuIndex))return 240;
        if(memcmp(menuArt.logo,vcLogo,sizeof vcLogo)||memcmp(menuArt.noise,menuNoise,sizeof menuNoise))return 241;
        for(int i=0;i<7;i++)if(memcmp(menuArt.labels[i],menuLabels[i],252))return 241;
        for(int i=0;i<37;i++){
            if(!routePage(i))return 240;
            if(memcmp(Core::route,Source::steps+routeStart[i],routeStart[i+1]-routeStart[i]))return 241;
        }
        for(int i=0;i<5;i++){
            if(!weatherPage(i))return 240;
            if(memcmp(Core::sky,Source::climate+i*24,sizeof Core::sky))return 241;
        }
        for(int i=0;i<12;i++){
            if(!handPage(i))return 240;
            if(memcmp(hands,Source::handPos+i*16,sizeof hands))return 241;
        }
        for(int n:reads)if(!n)return 242;
        if(handPage(-1)||handPage(12)||routePage(37)||weatherPage(5))return 242;
        tick(Pause,0);tick(0,0);
        int menuReads=reads[menuIndex];
        tick(Brake,0);tick(0,0);tick(Gas,0);tick(0,0);
        if(!menuLoaded||reads[menuIndex]!=menuReads)return 242;
        tick(Pause,0);tick(0,0);
        int before[ARRAY_SIZE(reads)];memcpy(before,reads,sizeof reads);
        for(int i=0;i<64;i++)tick(0,.033f);
        if(!ready||pausePage>=0||memcmp(before,reads,sizeof reads))return 242;
        puts("PASS all 59 core blocks, meshes and source tables, menu cache, zero extra core reads in 64 stationary frames");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"language")){
        if(!ready||english)return 239;
        tick(Start,0);tick(0,0);if(pageIndex>=0)return 240;
        useCar();if(driver<0)return 241;
        health=8;armour=0;actors[driver].hits=788;
        typeKey(27);for(int k:{35,17,31,23,20,30,51})typeKey(k);
        typeKey(41);
        if(health!=maxHealth()||armour!=maxArmour()||score!=250000||streetMoney!=250000||actors[driver].hits)return 242;
        tick(0,.05f);shot("hesoyam.rgb");
        restartStage(Hotel);
        if(score!=250000||applyCode("HESOYAMM"))return 243;
        puts("PASS HESOYAM typed, cash, health, armour, repair and Enter without intro replay");
        dialogue(0);tick(0,.04f);
        uint8_t original[sizeof caption];memcpy(original,caption,sizeof caption);
        auto press=[](int key){tick(key,.05f);tick(0,.05f);};
        press(Pause);press(Gas);press(Gas);press(Start);press(Gas);press(Start);
        if(pausePage!=4||option!=7||!english||!memcmp(original,caption,sizeof caption))return 244;
        shot("language.rgb");
        press(Pause);press(Pause);
        if(!Voice::video||!Voice::background)return 245;
        Voice::cursor=Voice::cue;Voice::frame(0);shot("english.rgb");
        // Force ink into both the picture and the black lower border, then
        // advance several video frames and display a blank caption.
        Voice::sound=false;Voice::cue=Voice::cursor;
        memset(caption,255,sizeof caption);
        Voice::frame(0);
        if(screen[130][40]!=0xffff)return 246;
        auto last=Voice::lastFrame;
        Voice::frame(.16f);
        if(Voice::lastFrame==last)return 247;
        memset(caption,0,sizeof caption);Voice::frame(0);
        for(int y=123;y<135;y++)for(auto pixel:screen[y])if(pixel)return 248;
        for(int j=0;j<2;j++){
            if(j)bonusScene(9);else briefing(52);
            Voice::frame(0);if(!Voice::file||pageIndex<1024)return 249;
            memcpy(original,caption,sizeof caption);
            switchLanguage();if(!memcmp(original,caption,sizeof caption))return 250;
            switchLanguage();if(memcmp(original,caption,sizeof caption))return 251;
        }
#ifdef TEST_SAVE
        english=false;loadLanguage();if(!english)return 252;
#endif
        puts("PASS English menu, main, talk, bonus, pause switching and subtitle frame cleanup");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"roadtest")){
        if(!ready||!RoadGrip::enabled)return 201;
        auto flat=[](float x,int wet=0){
            px=x;py=-849.5f;weather=wet;
            if(!loadCell(cellFor(px,py)))abort();
            foot=elevation(px,py)/32.f;
        };
        auto trial=[](int model,float v,unsigned keys,int ticks,float step=.02f){
            Actor car{};car.model=model;box={};yaw=0;speed=v;
            for(int i=0;i<ticks;i++)dynamics(car,keys,step);
            return speed;
        };
        flat(83);
        float road=trial(0,0,Gas,100);
        flat(83,2);float wet=trial(0,0,Gas,100);
        flat(560);float sand=trial(0,0,Gas,100);
        flat(420);float grass=trial(0,0,Gas,100);
        printf("2 seconds: dry %.2f wet %.2f sand %.2f grass %.2f m/s\n",road,wet,sand,grass);
        if(!(road>wet&&wet>sand&&road>grass&&grass>sand))return 202;
        flat(83);
        float sport=trial(3,0,Gas,100),sedan=trial(1,0,Gas,100);
        printf("Launch: Infernus %.2f Admiral %.2f Oceanic %.2f m/s\n",sport,road,sedan);
        if(sport<=road||sedan>=road)return 203;
        if(collisionDamage(0,100)!=67||collisionDamage(3,100)!=90)return 204;
        trial(0,17,Hand,10);
        if(!box.wheel[0]||box.wheel[1]||box.wheel[3])return 210;
        trial(1,0,Gas|Brake,5);
        if(speed||box.wheel[0]||!box.wheel[1])return 211;
        // Same initial velocity with a tap, a sustained turn and release.
        // Repeat at the substeps used at different frame and vehicle speeds.
        for(int model=0;model<5;model++){
            float previous=0;
            for(int hz:{50,60,100,150}){
                Actor car{};car.model=model;
                trial(model,17,Right,hz/10,1.f/hz);
                float tap=box.input;
                for(int j=0;j<hz/2;j++)dynamics(car,Right,1.f/hz);
                if(tap<=0||tap>=box.input||yaw<.05f||!isfinite(yaw))return 214;
                if(previous&&fabsf(yaw-previous)>.04f)return 215;
                previous=yaw;
                for(int j=0;j<2*hz;j++)dynamics(car,0,1.f/hz);
                if(fabsf(car.steer)>.001f||fabsf(box.spin)>.04f||fabsf(box.slip)>.15f){
                    printf("Release model %d hz %d spin %.3f slip %.3f\n",model,hz,box.spin,box.slip);
                    return 216;
                }
            }
        }
        puts("PASS steering tap, hold, release and recovery at 50/60/100/150 steps per second");
        int tested=0;
        for(int i=0;i<107;i++){
            int model=i<5?i:cars;
            if(i>=5&&!getModel(0,i-5))return 205;
            if(rideKind(model)>1)continue;
            tested++;
            auto& p=RoadGrip::profile(model);auto& h=spec(model);
            if(!p.engine||fabsf(p.accel*.4f-h.engine)>.0001f)return 206;
            float rev=trial(model,0,Brake,400);
            if(rev>=0||rev<-(rideKind(model)==1?2.51f:i==100?20.84f:10.01f))return 207;
            for(int key:{int(Gas|Right),int(Right),int(Hand|Right),int(Brake|Right)}){
                trial(model,17,key,40);
                if(i<5)printf("model %d keys %d yaw %.1f speed %.1f side %.2f spin %.2f bank %.3f\n",i,key,yaw*57.296f,speed,box.slip,box.spin,box.bank);
                bool bike=rideKind(model)==1;
                if(!isfinite(yaw)||!isfinite(speed)||!isfinite(box.bank)||
                   fabsf(box.bank)>(bike?.62f:.3f)||fabsf(box.pitch)>.25f)return 208;
                if(bike&&key==Right&&speed>5&&box.spin>.2f&&box.bank>=0)return 213;
                float ang=yaw;
                trial(model,17,(key&~Right)|Left,40);
                if(fabsf(yaw+ang)>.025f){printf("asymmetry %d %.3f\n",i,yaw+ang);return 209;}
            }
        }
        if(tested!=84)return 212;
        puts("PASS 84 land vehicles, steering symmetry, wet, sand, grass, reverse, damage, wheel lock, burnout");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"drive")){
        if(!ready)return 201;
        puts("Model,km/h at 5s,0-100 seconds,80-0 metres,steer 100ms deg,yaw 0.6s deg,slip m/s,handbrake slip m/s");
        for(int i=0;i<107;i++){
            Actor car{};car.model=i<5?i:cars;
            if(i>=5&&!getModel(0,i-5))return 202;
            if(rideKind(car.model)>1)continue;
            auto& h=spec(car.model);
            auto reset=[&](float v){speed=v;box={};yaw=0;weather=0;};
            reset(0);
            int reach=0;float kmh=0;
            for(int j=1;j<=1500;j++){
                dynamics(car,Gas,.02f);
                if(speed*3.6f>=100&&!reach)reach=j;
                if(j==250)kmh=speed*3.6f;
                if(!isfinite(speed)||fabsf(speed)>max(100.f,h.maxSpeed*1.1f))return 203;
            }
            reset(80/3.6f);float stopping=0;
            for(int j=0;speed>0&&j<1000;j++){
                float v=speed;dynamics(car,Brake,.02f);stopping+=(v+speed)*.01f;
            }
            if(speed>0||!isfinite(speed))return 204;
            reset(17);float steer=0;
            for(int j=0;j<30;j++){
                dynamics(car,Right,.02f);if(j==4)steer=car.steer;
            }
            float angle=yaw,slip=box.slip;
            reset(17);
            for(int j=0;j<30;j++)dynamics(car,Right|Hand,.02f);
            const char* names[]={"ADMIRAL","OCEANIC","SENTINEL","INFERNUS","SPAND"};
            printf("%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",i<5?names[i]:fleet[0].name,kmh,reach*.02f,stopping,steer*57.296f,angle*57.296f,slip,box.slip);
        }
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"physics")){
        if(!ready||roadCount!=1130)return 201;
        script.hour=12;
        tick(Gas|CityMap,.05f);
        if(body.vy<=0||body.vy>=1.55f||pausePage>=0)return 202;
        for(int i=0;i<8;i++)tick(Gas|Hand,.05f);
        if(fabsf(body.vy-4.8f)>.01f)return 203;
        tick(Jump,.05f);
        if(!jumpHeight||body.vy<4)return 204;
        while(jumpHeight>0)tick(0,.05f);
        if(lastPose<211||lastPose>=216)return 205;
        shot("landing.rgb");
        restartStage(Hotel);
        tick(0,.05f);shot("gpswalk.rgb");
        auto linePixels=[](){
            int n=0;
            for(int y=100;y<=128;y++)for(int x=7;x<=35;x++)if(screen[y][x]==rgb(255,66,164))n++;
            return n;
        };
        if(linePixels()<5)return 221;
        useCar();if(driver<0)return 206;
        tick(0,.05f);shot("gpsdrive.rgb");
        if(!closePaint||GPS::count<3||lastPose!=-10-actors[driver].model)return 207;
        int ink=linePixels();
        if(ink<5)return 208;
        Work::job=Work::Taxi;Work::destination={-850,-500,7};guide();
        if(GPS::count<5||GPS::endX!=-850)return 209;
        Work::destination.x+=1;guide();if(GPS::endX!=-850)return 222;
        float sx=px;px+=30;guide();
        if(GPS::startX!=px||GPS::endX!=-849||!GPS::count)return 223;
        px=sx;Work::job=Work::None;
        for(int i=1;i<GPS::count;i++){
            auto a=GPS::path[i],b=GPS::path[i-1];
            if(sq(a.x-b.x)+sq(a.y-b.y)>90*90)return 210;
        }
        FX::stop();speed=2;box.gear=1;FX::update(Gas);
        auto& engine=FX::channels[0];
        int low=engine.pitch;speed=9;
        for(int i=0;i<28;i++)FX::update(Gas);
        if(engine.pitch<=low||!engine.id||engine.offset>=FX::stride*256)return 211;
        effect(18);FX::update(Gas);if(FX::channels[3].id!=18||!engine.id)return 224;
        FX::stop();
        FX::update(Hand);if(FX::channels[2].id!=25||!engine.id)return 212;
        FX::stop();
        auto& car=actors[driver];
        auto turn=[&](int flags){
            speed=17;box={};yaw=0;
            for(int i=0;i<28;i++)dynamics(car,Right|flags,.02f);
            // Sideways speed at the rear tyres, not at the centre of mass:
            // on a normal turn the COM can move sideways without a skid.
            float rear=0;
            for(auto p:rig(car.model).mounts)rear=min(rear,p.y-spec(car.model).comY);
            return fabsf(box.slip+rear*box.spin);
        };
        float grip=turn(0),skid=turn(Hand);
        if(skid<=grip+1||!isfinite(speed))return 213;
        printf("PASS GPS %d pixels, M ignored, engine pitch, skid %.2f vs %.2f m/s\n",ink,skid,grip);
        if(!applyCode("ICANTTAKEITANYMORE")||!body.death||driver>=0)return 225;
        for(int i=0;i<25;i++)storyTick(0,.1f);
        if(body.death||body.vx||body.vy||health!=maxHealth()||!ready)return 226;
        for(int i=0;i<13;i++){
            restartStage(Hotel);if(!outfit(i))return 214;
            hurt();
            for(int j=0;j<12;j++){
                body.hit=j<7?(6.8f-j)/13:0;
                body.land=j<7?0:(11.8f-j)/16.66f;
                render();if(lastPose!=204+j||!ready)return 215;
            }
            health=0;hurt(Hotel);
            for(int j=0;j<12;j++){
                body.death=(j+.2f)/12;render();
                if(lastPose!=192+j||!ready)return 216;
            }
        }
        restartStage(Hotel);outfit(0);
        for(int i=0;i<132*8;i++){
            uint8_t bytes[1536];
            if(!readSprite(bytes,-1-i)||!any_of(bytes,bytes+1536,[](auto x){return x!=0;}))return 227;
        }
        puts("PASS 312 motion poses, 1056 NPC frames, taxi GPS, reroute, vehicle death");
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        actors[cars]=place({px,py+3,foot},0);
        knockDown(actors[cars],1.57f,3,true);
        for(int i=0;i<9;i++)tick(0,.1f);
        shot("fallen.rgb");
        health=1;armour=0;hostile=true;damageDelay=0;
        actors[cars+1]=place({px,py+1,foot},0);
        tick(0,.04f);hostile=false;
        if(!body.death||health!=0)return 217;
        for(int i=0;i<12;i++)tick(Gas|Use,.1f);
        if(driver>=0||lastPose!=203)return 218;
        shot("wasted.rgb");
        for(int i=0;i<13;i++)tick(0,.1f);
        if(body.death||health!=maxHealth()||!ready)return 219;
        puts("PASS 13 outfits, landing, hit, death, hospital, NPC fall");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"shore")){
        if(!ready)return 221;
        restartStage(Hotel);
        px=775.5f;py=-849.5f;yaw=1.5707963f;script.hour=12;
        if(!loadCell(cellFor(px,py)))return 222;
        foot=elevation(px,py)/32.f;
        tick(Gas|WTap,.1f);
        if(motion!=1)return 223;
        tick(0,.1f);
        float start=px;
        tick(Gas|WTap,.1f);
        for(int i=0;i<4;i++)tick(Gas,.1f);
        if(motion!=2||fabsf(px-start-1.617f)>.03f||fabsf(body.vx-4.8f)>.01f)return 224;
        shot("sprint.rgb");
        tick(0,.1f);if(motion||fabsf(body.vx-2.7f)>.01f)return 225;
        tick(Gas|WTap,.4f);if(motion!=1)return 226;
        tick(Gas|WTap,.06f);if(motion!=2)return 227;
        tick(0,.4f);tick(Gas|WTap|WPair,.05f);if(motion!=2)return 228;
        tick(Gas|Duck,.05f);if(motion!=1)return 229;
        tick(Gas|Hand,.05f);if(motion!=2)return 230;
        tick(0,.4f);
        for(int i=0;i<60;i++)walk(Gas|Hand,.2f);
        if(!ready||px<790||foot<5.25f||foot>=6||motion!=1)return 231;
        tick(0,.05f);shot("shore.rgb");
        if(!sea(1700,0)||sea(500,-850))return 232;
        waterLayers=5;tick(0,.05f);
        auto bare=screen[116][40];
        waterLayers=0;tick(0,.05f);
        if(screen[116][40]==bare)return 233;
        restartStage(Hotel);tick(Use,.05f);if(driver<0)return 234;
        tick(Gas|WTap|WPair,.05f);if(braking||runGesture.running)return 235;
        restartStage(Hotel);tick(0,.1f);
        if(!Room::enter(0))return 236;
        tick(Gas|WTap,.06f);tick(0,.06f);tick(Gas|WTap,.06f);
        if(motion!=2)return 237;
        tick(Pause,.06f);tick(0,.06f);tick(Pause,.06f);tick(0,.06f);
        tick(Gas|WTap,.06f);
        if(pausePage>=0||motion!=1)return 238;
        Room::close();
        puts("PASS double tap indoors and gesture reset on pause");
        puts("PASS W taps, hold, release, repeat in one frame, crouch, space, shoreline, vehicle throttle");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"locations")){
        for(int i=0;i<3;i++)for(int j=0;j<numRestarts[i];j++){
            auto& r=restarts[i][j];printf("RESTART %d %.2f %.2f %.2f %.2f\n",i,r.pos[0],r.pos[1],r.pos[2],r.heading);
        }
        for(int i=0;i<garageCount;i++){
            auto& g=garages[i];
            printf("GAR %d %d",i,g.kind);
            for(float c:g.coords)printf(" %.2f",c);
            puts("");
        }
        return ready?0:110;
    }
    if(argc==2&&!strcmp(argv[1],"pickups")){
        for(int i=0;i<pickCount;i++){
            auto& p=pickups[i];
            printf("ITEM %d %d %d %.3f %.3f %.3f",i,p.kind,p.model,p.pos.x,p.pos.y,p.pos.z);
            if(p.kind==-3)printf(" %.8s %d",properties[p.model].key,properties[p.model].price);
            puts("");
        }
        return ready?0:107;
    }
    if(argc==2&&!strcmp(argv[1],"inventory")){
        if(!ready)return 101;
        int packages=0,homes=0,items=0,bribes=0,pkg=-1,home=-1;
        for(int i=0;i<pickCount;i++){
            auto& p=pickups[i];
            if(p.kind==-1){packages++;pkg=i;}
            if(p.kind==-3&&p.model>=8&&properties[p.model].price>0){homes++;home=i;}
            if(p.kind>=0&&p.model>=259&&p.model<=290)items++;
            if(p.kind>=0&&p.model==-4)bribes++;
        }
        printf("SCM: %d packages, %d homes, %d weapons, %d bribes\n",packages,homes,items,bribes);
        if(pkg<0||home<0)return 102;
        restartStage(Chapters::finish);
        streetMoney=77;score+=77;armour=82;weapon(284,137);
        own(pkg);own(home);checkpoint();
        int expected=score;
        if(!ready||saveWarning||!found(pkg)||!found(home))return 103;
        streetMoney=armour=equipped=bullets[26]=0;
        restartStage(resumeStage());
        if(!ready||stage!=243||streetMoney!=177||armour!=82||equipped!=26||bullets[26]!=137||
           !found(pkg)||!found(home)||hiddenCount!=1||propertyOwned!=1||score!=expected)return 104;
        puts("PASS inventory, property, package, cash and finale");
        int store=-1;
        for(int i=0;i<pickCount;i++)if(pickups[i].kind==-3&&pickups[i].model==0)store=i;
        if(store<0)return 114;
        stage=84;own(store);if(found(store))return 115;
        stage=243;own(store);
        if(!found(store)||score!=expected-70000)return 116;
        supplies(1440);
        px=pickups[store].pos.x;py=pickups[store].pos.y;foot=pickups[store].pos.z;
        supplies(0,Collect);if(score!=expected-62000||income[0]>=1)return 117;
        auto p=pickups[home].pos;
        px=p.x;py=p.y;foot=p.z;
        if(!loadCell(cellFor(px,py)))return 118;
        actors[1]=place({px,py,foot},3);driver=1;
        for(int k=0;k<8&&driver>=0;k++){yaw=k*.3927f;garageAction(Collect);}
        if(driver>=0||!parkedAt[6])return 119;
        driver=1;actors[1].active=true;actors[1].hits=765;wanted=5;
        px=-4;py=-1257;
        if(!garageAction(Collect)||wanted||actors[1].hits||fees!=100)return 120;
        completedJobs=4;income[0]=3400;checkpoint();memset(parkedAt,0,sizeof parkedAt);
        restartStage(resumeStage());
        if(score!=expected-62100||parkedAt[6]!=4||income[0]!=3400||completedJobs!=4)return 121;
        px=p.x;py=p.y;foot=p.z;loadCell(cellFor(px,py));
        for(int i=0;i<16&&parkedAt[6];i++){yaw=i*.3927f;garageAction(Collect);}
        if(parkedAt[6]||!actors[1].active||actors[1].model!=3)return 122;
        puts("PASS business unlock, income, Pay n Spray, fees, garage and job saves");
        Ramp::done[0]=1;Ramp::done[1]=4;wonTrials=16383;
        stats={0xffffff,4095,{0xffffffff,15}};
        taxiFares=100;medicDone=iceDone=true;
        achievements=191;armour=150;checkpoint();stats={};
        taxiFares=0;medicDone=iceDone=false;
        Ramp::done[0]=Ramp::done[1]=wonTrials=0;
        achievements=armour=0;restartStage(resumeStage());
        if(achievements!=191||health!=150||armour!=150||Ramp::count()!=2||wonTrials!=16383)return 143;
        if(taxiFares!=100||!medicDone||!iceDone)return 220;
        if(jumpCount()!=36||listCount()!=4||stats.shops!=4095)return 174;
        puts("PASS restored imports, jumps, stores, chopper records and health/armour bonuses");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"rooms")){
        if(!ready)return 184;
        restartStage(243);held=0;
        px=235;py=-1277.5f;yaw=-1.57079633f;foot=11;
        if(!loadCell(cellFor(px,py)))return 185;
        for(int i=0;i<64&&Room::id<0;i++){
            float start=px;storyTick(Gas,.06f);
            if(fabsf(px-start)>.105f||fabsf(py+1277.5f)>.01f)return 185;
            if(i==32){render();shot("oceanstreet.rgb");}
        }
        if(Room::id!=0||!Room::lobby||Room::loadedBytes!=Room::previewSize)return 185;
        render();shot("oceandoor.rgb");
        for(int i=0;i<65;i++)storyTick(Gas,.06f);
        if(px>225||!Room::clear(Room::x,Room::y))return 185;
        render();shot("oceanwalk.rgb");
        for(int i=0;i<85&&Room::id==0;i++)storyTick(Brake,.06f);
        if(Room::id>=0||px<230.5f||px>230.7f||fabsf(yaw+1.57079633f)>.01f)return 185;
        render();if(!ready||error)return 185;
        puts("PASS Ocean View street/lobby crossing, continuous heading and return");
        restartStage(Hotel);held=0;
        px=235;py=-1277.5f;yaw=-1.57079633f;foot=11;
        if(!loadCell(cellFor(px,py)))return 238;
        for(int i=0;i<80&&stage==Hotel;i++)storyTick(Gas,.06f);
        if(stage!=Ken||pageIndex<0||!ready)return 239;
        restartStage(Ken);
        if(px<=Room::threshold||Room::id>=0||!ready)return 240;
        for(int i=0;i<80&&Room::id<0;i++)storyTick(Gas,.06f);
        if(Room::id!=0||stage!=Ken||pageIndex>=0)return 241;
        puts("PASS hotel mission advances once, resumed checkpoint can walk inside");
        for(int i=0;i<int(ARRAY_SIZE(doors));i++){
            restartStage(243);held=0;
            auto d=doors[i];px=d.x+.5f;py=d.y+.5f;
            if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 185;
            foot=elevation(px,py)/32.f;
            float heading=yaw;
            tick(DoorKey,.05f);
            for(int j=0;j<2&&Room::id!=i;j++){tick(0,.05f);tick(NextWeapon,.05f);}
            if(Room::id!=i||Room::count<(i>=19?500:1500)||!Room::clear(Room::x,Room::y))return 186;
            char file[40];snprintf(file,sizeof file,"room%d.rgb",i);shot(file);
            if(getenv("VC_ANGLES")){
                for(int j=0;j<8;j++){
                    yaw=j*.78539816f;render();
                    snprintf(file,sizeof file,"room%d-%d.rgb",i,j);shot(file);
                }
            }
            for(int j=0;j<60;j++)storyTick(Gas|Right|Hand,.05f);
            if(!Room::clear(Room::x,Room::y))return 187;
            if(i==13){
                int cash=score;
                tick(Job,.05f);shot("range.rgb");
                for(int j=0;j<1199&&Room::seconds>0;j++){
                    float dx=Room::aim(1)-Room::cursor;
                    storyTick(fabsf(dx)<5?Action:dx>0?Right:Left,.05f);
                }
                if(Room::seconds>0||!(achievements&64)||score!=cash+500)return 188;
            }
            fastMode=false;tick(0,.05f);fastMode=true;
            tick(DoorKey,.05f);
            if(Room::id>=0||yaw!=heading||px!=d.x+.5f||py!=d.y+.5f||!ready||error)return 189;
        }
        tick(0,0);tick(Pause,0);tick(0,0);tick(Brake,0);tick(0,0);tick(Start,0);tick(0,0);
        tick(NextWeapon,0);if(pausePage!=1||!mapExtras)return 220;
        shot("moremap.rgb");
        puts("PASS 21 interior areas, movement, exits, both render modes and shooting range");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"combat")){
        if(!ready)return 200;
        restartStage(Hotel);
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        auto& car=actors[0];auto& other=actors[1];
        car=place({px,py,foot},0);other=place({px,py+4.7f,foot},0);
        other.parked=false;
        speed=22;box={};
        if(!impactCar(car,other,px,py+.1f,0,1)||car.hits<=0||other.hits<=0||
            speed<=0||speed>=12||thrown[0].active||other.parked||other.vy<=10||wanted||firstKill)return 201;
        int hits=other.hits;
        speed=22;
        if(!impactCar(car,other,px,py+.1f,0,1)||other.hits!=hits||wanted)return 205;
        float y=other.y;
        updateActors(.1f);
        if(other.y<=y||other.stun<=0)return 202;
        other=place({px+2.25f,py+1,foot},0);
        if(impactCar(car,other,px,py+.1f,0,1))return 203;
        other.angle=1.5708f;other.x=px+.8f;other.y=py+3;
        speed=16;
        if(!impactCar(car,other,px,py+.1f,0,1)||fabsf(box.spin)<.1f)return 204;
        for(int w:{12,13,14,15,29,30}){
            restartStage(Hotel);held=0;
            fill_n(actors,ARRAY_SIZE(actors),Actor{});
            weapon(258+w,7);magazine();
            float dist=w==30?4:10;
            auto& target=actors[cars];
            target=place({px,py+dist,foot},0);
            actors[cars+1]=place({px+1,py+dist,foot},1);
            actors[1]=place({px+1,py+dist,foot},2);
            civilians(Action,.05f);
            if(Ordnance::shot.arm!=w||target.down||bullets[w]!=6)return 205;
            for(int j=0;j<40&&Ordnance::shot.arm;j++)Ordnance::update(.05f);
            if(Ordnance::shot.arm||Ordnance::ttl<=0||health!=100)return 206;
            if(w==13){if(!target.stun||target.down||actors[1].hits)return 207;}
            else if(!target.down||!actors[cars+1].down||!actors[1].hits)return 208;
            if(w==14){render();hud();guide();shot("flames.rgb");}
        }
        restartStage(Hotel);held=0;
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        actors[cars]=place({px,py+12,foot},0,3.14159f);
        weapon(286,10);noticeTime=0;
        tick(AimKey,.05f);shot("scope.rgb");if(zoom!=4)return 209;
        tick(AimKey|Action,.05f);if(!actors[cars].down)return 210;
        tick(0,.05f);if(zoom||!ready)return 211;
        if(!fullCrowd)return 221;
        Actor guard{};guard.model=15;
        for(int i=4;i<=6;i++){
            wanted=i;if(spriteFrame(guard)/64!=Ped::swat+i-4)return 222;
        }
        for(int m=0;m<Ped::count;m++){
            guard.model=m;wanted=0;
            if(spriteFrame(guard)/64!=m||!bulkRead(peopleFile,scratch.sprite,1536,spriteFrame(guard)*1536))return 223;
        }
        puts("PASS 132 NPC models, SWAT, FBI, army, single contact, slide, scope, grenade, gas, fire and rockets");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"police")){
        if(!ready||numRestarts[0]!=4||numRestarts[1]!=4)return 190;
        int fines[]={100,100,200,400,600,900,1500};
        for(float velocity:{4.f,12.f,22.f,40.f}){
            restartStage(Hotel);fill_n(actors,ARRAY_SIZE(actors),Actor{});spawnTimer=50;
            auto& car=actors[0];auto& npc=actors[3];
            driver=0;speed=velocity;box={};
            car=place({px,py,foot},0);npc=place({px,py+4.7f,foot},0);npc.parked=false;
            if(!impactCar(car,npc,px,py+.1f,0,1))return 221;
            for(int i=0;i<24;i++){updateActors(.05f);streetLife(.05f);}
            if(!npc.active||npc.parked||npc.wreck||npc.stun||wanted||firstKill||patrol>=0||thrown[0].active)return 222;
            npc.hits=1000;
            if(!streetLife(.05f)||!npc.active||!npc.wreck||!thrown[0].recover||firstKill||wanted)return 223;
            for(int i=0;i<40;i++){updateActors(.05f);streetLife(.05f);}
            if(!npc.active||!thrown[0].active||thrown[0].down||firstKill||wanted)return 224;
        }
        restartStage(Hotel);fill_n(actors,ARRAY_SIZE(actors),Actor{});
        for(int i=0;i<2;i++){
            auto& p=actors[cars+i];p=place({px,py+12,foot},1);
            Ordnance::launch(29,&p);Ordnance::update(2);
            if(wanted!=i||firstKill!=(i==0))return 225;
        }
        if(!applyCode("LEAVEMEALONE")||wanted||firstKill)return 226;
        puts("PASS four car impacts, persistent wreck, live driver, two separate fatal blasts");
        restartStage(Hotel);fill_n(actors,ARRAY_SIZE(actors),Actor{});
        auto& walker=actors[cars];
        walker=place({px,py+1,foot},0);walker.parked=false;
        driver=0;actors[0]=place({px,py,foot},0);speed=5;box={};spawnTimer=50;
        int loot=dropIndex;
        drive(0,.04f);
        if(!walker.down||!walker.recover||wanted||firstKill||loot!=dropIndex)return 234;
        for(int i=0;i<34;i++)updateActors(.05f);
        if(walker.down||!walker.active||walker.anim!=Life::Rise||firstKill||wanted)return 235;
        walker=place({px,py+1,foot},0);speed=12;drive(Gas,.04f);
        if(!walker.down||walker.recover||!firstKill||wanted)return 236;
        auto& victim=actors[cars+1];victim=place({px,py+12,foot},1);
        Ordnance::launch(29,&victim);Ordnance::update(2);
        if(wanted!=1||firstKill||!victim.down)return 237;
        puts("PASS low speed recovery without loot, fatal impact plus blast starts pursuit");
        restartStage(Hotel);fill_n(actors,ARRAY_SIZE(actors),Actor{});
        for(int i=1;i<cars;i++)actors[i]=place({px+i,py+1,foot},0);
        actors[3].x=px+24;actors[3].clock=.26f;
        if(patrolSlot()!=-1)return 227;
        actors[3].clock=0;actors[3].wreck=true;
        if(patrolSlot()!=-1)return 228;
        actors[3].wreck=false;
        if(patrolSlot()!=3)return 229;
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        auto& guard=actors[officer];
        guard=place({px,py+6,foot},15,3.14159265f);
        if(!sight(guard,px,py,foot))return 230;
        actors[1]=place({px,py+3,foot},0);
        if(sight(guard,px,py,foot))return 231;
        crime(2);patrol=2;actors[2]=place({px+5,py+4,foot},2);
        guard.clock=1;damageDelay=0;int hp=health;
        streetLife(.05f);if(hp!=health||arrestTime)return 232;
        actors[1].active=false;chaseTime=.02f;streetLife(.05f);
        if(wanted!=2||chaseTime<4)return 242;
        actors[1].active=true;chaseTime=.02f;streetLife(.05f);
        if(wanted!=1)return 243;
        knockDown(guard,0,2,true);streetLife(.05f);
        if(patrol!=-1||policeTimer<4||actors[2].speed)return 233;
        puts("PASS no replacement during contact, vehicle cover, delayed reinforcements");
        for(int i=0;i<2;i++)for(int k=0;k<4;k++){
            restartStage(243);
            auto& r=restarts[i][k];px=r.pos[0];py=r.pos[1];
            if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 191;
            foot=elevation(px,py)/32.f;
            equipped=20;bullets[20]=37;armour=75;wanted=2;int before=score;
            recoverPlayer(i);
            if(!ready||px!=r.pos[0]||py!=r.pos[1]||equipped||bullets[20]||armour||wanted||score!=before-(i?200:100))return 192;
        }
        streetMoney=10000;
        for(int i=1;i<=6;i++){
            restartStage(Hotel);crime(i);int before=score;
            if(!streetLife(.05f)||patrol<0||rideId(actors[patrol].model)!=policeModel())return 193;
            auto& car=actors[patrol];car.x=px;car.y=py+3;car.z=foot;
            if(!streetLife(.05f)||!actors[officer].active||actors[officer].model!=15)return 194;
            if(i==2){script.hour=12;yaw=0;render();hud();guide();shot("patrol.rgb");}
            auto& cop=actors[officer];cop.x=px;cop.y=py+1;
            for(int j=0;j<24&&wanted;j++)storyTick(0,.1f);
            if(!ready||wanted||arrestTime||score!=before-fines[i]){
                printf("Fail arrest level %d wanted %d time %f money %d / %d\n",i,wanted,arrestTime,score,before);
                return 195;
            }
        }
        restartStage(Hotel);useCar();
        if(driver<0)return 196;
        for(int i=0;i<3;i++){tick(CameraKey,.05f);tick(0,.05f);if(carCamera!=(i+1)%3||!ready)return 197;}
        restartStage(Hotel);fill_n(actors,ARRAY_SIZE(actors),Actor{});
        auto& ped=actors[cars+1];ped=place({px,py+.5f,foot},1);ped.parked=false;
        Life::alarm(px,py,foot,Life::Gun);updateActors(.1f);if(ped.y<=py+.5f)return 198;
        puts("PASS six wanted levels, arrests, eight restarts, fees, NPC reactions, three driving cameras");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"street")){
        if(!ready)return 123;
        for(int model:{11,24,17,10,75}){
            restartStage(Hotel);
            if(!getModel(1,model))return 124;
            actors[1]=place({px,py,foot},cars+1);
            driver=1;held=0;
            storyTick(Job,.05f);
            if(!Work::job){printf("No job %d %s\n",model,notice);return 125;}
            int initial=score;
            for(int j=0;j<40&&Work::job&&Work::level==1;j++){
                auto p=Work::destination;
                px=p.x;py=p.y;foot=p.z;actors[1].x=px;actors[1].y=py;actors[1].z=foot;
                if(!loadCell(cellFor(px,py)))return 126;
                storyTick(Action,.15f);
            }
            if(!ready||score<=initial||stage!=Hotel)return 127;
            printf("Paid %d for service model %d\n",score-initial,model);
            if(Work::job){storyTick(Job,.05f);if(Work::job)return 128;}
        }
        restartStage(Hotel);
        if(completedJobs!=5)return 129;
        held=0;storyTick(Jump,.1f);if(jumpHeight<=0)return 130;
        for(int i=0;i<16;i++)storyTick(0,.1f);
        if(jumpHeight!=0)return 131;
        weapon(274,50);magazine();
        for(int i=0;i<17;i++)fireRound();
        if(!reloadTime||rounds||bullets[16]!=33)return 132;
        for(int j=0;j<12;j++)storyTick(0,.1f);
        if(rounds!=17||reloadTime)return 133;
        actors[0].hits=900;driver=0;health=23;
        if(!applyCode("ASPIRINE")||health!=100||actors[0].hits)return 134;
        actors[0].hits=1100;
        if(!streetLife(.1f)||driver!=-1||actors[0].active||health!=55)return 135;
        int spots=0;
        for(auto& loc:parking){
            stage=100;px=loc.x*.25f;py=loc.y*.25f-6;foot=loc.z*.25f;
            fill_n(actors,ARRAY_SIZE(actors),Actor{});
            parkingSpot();if(actors[cars-1].active)spots++;
        }
        if(spots!=int(ARRAY_SIZE(parking)))return 136;
        effect(18);FX::update(0);
        if(!FX::file||FX::channels[3].offset<=0)return 137;
        for(auto& s:FX::table){
            if(!s[0])continue;
            effect(s[0]);FX::update(0);
            if(!FX::file||FX::channels[3].offset<=0)return 138;
        }
        FX::stop();
        puts("PASS five service jobs, jump, clips, damage, repair, 176 parking locations, SFX bank");
        restartStage(243);
        for(auto& store:stores){
            px=store.x+.5f;py=store.y+.5f;
            if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 144;
            foot=elevation(px,py)/32.f;
            for(int i=0;i<store.n;i++){
                auto item=goods[store.first+i];
                int cost=score;armour=0;bullets[item.id]=0;
                if(!shop(Collect|(i?NextWeapon:0))||score!=cost-item.cost||
                   (item.id?bullets[item.id]!=item.amount:armour!=100))return 145;
            }
        }
        int cost=score;
        restartStage(243);if(cost!=score)return 146;
        puts("PASS 6 shops, 32 offers and costs");
        unsigned frames=0;
        for(int i=0;i<4;i++){
            restartStage(243);
            if(!getModel(1,91))return 147;
            auto p=heliRoute[heliStart[i]];
            px=p[0];py=p[1]-22;foot=12;yaw=0;
            if(!loadCell(cellFor(px,py)))return 148;
            actors[1]=place({px,py,foot},cars+1);
            driver=1;held=0;
            storyTick(Job,.05f);
            if(Work::job!=Work::Chopper||Work::phase!=i)return 149;
            for(int k=0;k<20000&&Work::job;k++){
                float x=Work::destination.x-px,y=Work::destination.y-py;
                float turn=remainderf(atan2f(x,y)-yaw,6.2831853f);
                unsigned keys=turn>.04f?Right:turn<-.04f?Left:0;
                if(fabsf(turn)<.2f&&x*x+y*y>sq(4+speed*speed/21)&&speed<23)keys|=Gas;
                if(foot<Work::destination.z-2)keys|=Jump;
                if(foot>Work::destination.z+5&&x*x+y*y<28*28)keys|=Hand;
                storyTick(keys,.05f);frames++;
                if(k==8&&i==1){render();hud();guide();shot("chopper.rgb");}
            }
            if(!ready||!(achievements&(1<<i))){
                printf("Fail chopper %d step %d at %f %f %f\n",i,Work::level,px,py,foot);return 150;
            }
        }
        printf("PASS four Chopper Checkpoints routes, 85 targets, %u steering steps\n",frames);
        for(int id:{30,75,10}){
            restartStage(Hotel);
            if(!getModel(1,id))return 151;
            actors[1]=place({px,py,foot},cars+1);driver=1;held=0;
            storyTick(Job,.05f);
            if(!Work::job)return 152;
            int n=completedJobs,goal=id==30?50:12;
            for(int j=0;j<goal*25&&Work::job;j++){
                auto p=Work::destination;
                px=p.x;py=p.y;foot=p.z;
                if(!loadCell(cellFor(px,py)))return 153;
                storyTick(j%2?0:Action|Horn,.1f);
            }
            if(completedJobs!=n+goal){printf("Fail job %d count %d\n",id,completedJobs-n);return 154;}
        }
        if(achievements!=63||health!=150||armour!=150||!iceDone)return 155;
        puts("PASS Distribution, Pizza Boy and Vigilante rewards");
        for(int id:{10,31,24,17,11}){
            restartStage(Hotel);held=0;
            if(!getModel(1,id))return 224;
            actors[1]=place({px,py,foot},cars+1);
            health=80;armour=0;bullets[19]=0;
            storyTick(Use,.05f);
            if(driver!=1||(id==10&&bullets[19]!=5)||(id==31&&armour!=150)||(id==24&&health!=100))return 225;
            if(id==10||id==31)continue;
            if(id==11)taxiFares=99;
            storyTick(Job,.05f);
            if(!Work::job)return 226;
            Work::level=12;
            for(int j=0;j<40&&Work::job;j++){
                auto p=Work::destination;
                px=p.x;py=p.y;foot=p.z;
                if(!loadCell(cellFor(px,py)))return 227;
                Work::update(Action,0,.1f);
            }
            if(Work::job)return 228;
        }
        if(!(achievements&128)||!medicDone||taxiFares!=100)return 229;
        speed=6;drive(Horn,.1f);
        if(taxiLift<=0||actors[driver].z<=foot)return 230;
        for(int i=0;i<12;i++)drive(0,.1f);
        if(taxiLift>0||actors[driver].z!=foot)return 231;
        restartStage(Hotel);health=100;armour=0;
        auto earned=achievements;
        for(int bonus:{128,0}){
            achievements=(earned&127)|bonus;damageDelay=0;
            Ordnance::x=px;Ordnance::y=py;Ordnance::z=foot;
            Ordnance::ttl=2;Ordnance::kind=14;Ordnance::pulse=0;
            if(!Ordnance::update(.1f)||health!=(bonus?100:90))return 232;
        }
        achievements=earned;
        puts("PASS police shotgun, Enforcer armour, ambulance health, paramedic, taxi jump and fire immunity");
        int carsByEvent[]={23,23,23,23,23,23,72,12,71,39,97,95,96,77};
        int gates=0;
        for(int i=0;i<14;i++){
            restartStage(243);
            if(!getModel(1,carsByEvent[i]))return 156;
            actors[1]=place({px,py,foot},cars+1);driver=1;held=0;
            storyTick(Job,.05f);
            if(i<6)for(int j=0;j<i;j++){storyTick(0,.01f);storyTick(NextWeapon,.01f);}
            if(Work::job!=Work::Trial||Work::phase!=i)return 157;
            int before=score,paid=Work::fee,win=Work::prize,expected=Work::gates;
            int n=0;
            auto arrive=[](){
                auto p=Work::destination;
                px=p.x;py=p.y;foot=p.z;
                if(!loadCell(cellFor(px,py)))abort();
            };
            arrive();
            if(i==10||i==12||i==13){
                for(int j=0;j<32000&&Work::job;j++){
                    float x=Work::destination.x-px,y=Work::destination.y-py;
                    float turn=remainderf(atan2f(x,y)-yaw,6.2831853f);
                    unsigned steer=turn>.034f?Right:turn<-.034f?Left:0;
                    unsigned power=fabsf(turn)>.15f||x*x+y*y<625?Hand:Gas;
                    if(power==Hand&&speed<4&&fabsf(turn)<.15f)power=Gas;
                    if(i==13&&x*x+y*y<sq(10+speed*speed/20)&&speed>4)power=Hand;
                    if(i==13){
                        steer=turn>.019f?Right:turn<-.019f?Left:0;
                        power=fabsf(turn)>.045f||(x*x+y*y<sq(5+speed*speed/19)&&speed>2)?Hand:Gas;
                    }
                    int old=Work::level;
                    storyTick(power|steer,.05f);
                    if(!Work::job||Work::level!=old)n++;
                }
            }else while(Work::job&&n<expected){
                arrive();if(elevation(px,py)==noFloor)return 158;
                storyTick(0,.05f);n++;
            }
            if(n!=expected||score!=before-paid+win||Work::job){
                printf("Fail trial %d at gate %d of %d pos %.2f %.2f target %.2f %.2f\n",i,n,expected,px,py,Work::destination.x,Work::destination.y);return 159;
            }
            gates+=n;
        }
        printf("PASS 14 time trials, %d gates and payouts\n",gates);
        if(wonTrials!=16383)return 160;
        for(int i=0;i<35;i++){
            restartStage(243);held=0;
            auto r=rampages[i];px=r.x+.5f;py=r.y+.5f;
            if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 161;
            foot=elevation(px,py)/32.f;
            int old=equipped,before=streetMoney;
            storyTick(Job,.05f);
            if(Ramp::current!=i||equipped!=r.weapon||Ramp::left!=r.goal)return 162;
            if(i==0){
                Ramp::seconds=.01f;storyTick(0,.1f);
                if(Ramp::current>=0||Ramp::passed(0)||equipped!=old)return 163;
                storyTick(Job,.05f);
            }
            if(r.kind==1||r.kind==2){
                actors[0]=place({px,py,foot},0);driver=0;
            }
            for(int j=0;j<r.goal;j++){
                fill_n(actors+1,ARRAY_SIZE(actors)-1,Actor{});
                yaw=0;speed=0;punch=shotFlash=0;
                int slot=r.kind==3?1:cars;
                auto& a=actors[slot];
                a=place({px,py+1,foot},r.kind==3?1:13);
                if(r.kind==2){speed=8;box={};drive(Gas,.001f);}
                else for(int k=0;k<8&&Ramp::left==r.goal-j;k++){
                    punch=shotFlash=0;civilians(Action,.05f);
                    if(Ordnance::special(equipped)){
                        damageDelay=1;
                        for(int t=0;t<12&&Ordnance::shot.arm;t++)Ordnance::update(.1f);
                    }
                }
                if(Ramp::left!=r.goal-j-1){printf("Fail rampage %d at %d\n",i,j);return 164;}
                Ramp::update(0,.1f);
            }
            if(Ramp::current!=-1||!Ramp::passed(i)||equipped!=old||streetMoney<=before)return 165;
        }
        puts("PASS 35 rampages, timeout, weapons, drive-by, impacts and rewards");
        auto visit=[](int x,int y){
            px=x+.5f;py=y+.5f;
            if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)abort();
            foot=elevation(px,py)/32.f;
        };
        for(int i=0;i<36;i++){
            restartStage(243);
            auto p=stuntJumps[i];visit(p.x,p.y);
            actors[0]=place({px,py,foot},0);driver=0;speed=20;
            for(int j=0;j<90&&!jumped(i);j++){
                storyTick(j?0:Jump,.05f);
                if(i==8&&j==19){render();hud();guide();shot("stunt.rgb");}
            }
            if(!jumped(i)||!ready||Stunt::id>=0||fabsf(px-p.u-.5f)>.1f||fabsf(py-p.v-.5f)>.1f)return 175;
        }
        restartStage(243);
        for(auto p:foodStops){
            visit(p.x,p.y);health=64;int money=score;
            storyTick(Collect,.1f);storyTick(0,.1f);
            if(score!=money-36||health!=100)return 176;
        }
        for(auto p:shopkeepers){
            restartStage(243);
            visit(p.x,p.y);weapon(274,50);int money=score;
            for(int j=0;j<31;j++)storyTick(Action,.1f);
            if(score!=money+1000||wanted)return 177;
        }
        restartStage(243);
        visit(223,-1276);hiddenCount=70;armour=0;
        storyTick(Horn,.1f);
        if(armour!=150||bullets[32]<500||bullets[29]<8)return 178;
        int autos=-1;
        for(int j=0;j<pickCount;j++)if(pickups[j].kind==-3&&pickups[j].model==1)autos=j;
        if(autos<0)return 179;
        own(autos);restartStage(243);
        int money=score;
        for(auto& d:imports){
            visit(importBay.x,importBay.y);
            if(d.model>=fixedCars&&!getModel(1,d.model-fixedCars))return 180;
            actors[1]=place({px,py,foot},d.model<fixedCars?d.model:cars+1);driver=1;speed=0;held=0;
            storyTick(Collect,.05f);
            if(driver>=0)return 181;
        }
        if(listCount()!=4||businessCap(1)!=9000||score!=money+94000)return 182;
        puts("PASS 36 jumps, 10 food stops, 12 stores, package rewards and all 24 Sunshine deliveries");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"campaign")){
        if(!ready||Chapters::finish!=243)return 80;
        auto f=fopen("chapters.test","rb");if(!f)return 81;
        unsigned steps=0,movies=0,lines=0,boatFrames=0,airFrames=0,flights=0,calls=0;
        auto watch=[&](){
            while(pageIndex>=1024){
                if(Voice::current<0){
                    if(Voice::video)movies++;
                    else if(Voice::bonus)calls++;
                    else return false;
                }
                int previous=pageIndex;
                bool video=Voice::video;
                lines++;tick(0,.04f);
                if(!ready||!Voice::file||(video&&(!Voice::video||!Voice::clipOffset)))return false;
                if(previous==pageIndex){
                    Voice::cursor=Voice::end-1;
                    tick(0,.04f);
                }
                if(previous==pageIndex)return false;
            }
            return ready;
        };
        for(int i=10;i<=13;i++){bonusScene(i);if(!watch())return 141;}
        restartStage(Passed);
        for(int s=Passed;s<Chapters::finish;s++){
            if(!watch())return 142;
            if(stage!=s||!ready)return 82;
            auto r=Chapters::r;
            if((r.task==Chapters::Drive||r.task==Chapters::Race)&&driver<0)useCar();
            if(!r.part)printf("Chapter %d %s %d USD\n",r.chapter+8,r.title,score);
            uint32 n;if(fread(&n,4,1,f)!=1)return 83;
            if(Chapters::airborne){
                fseek(f,n*4,SEEK_CUR);flights++;
                for(int j=0;j<8000&&stage==s;j++){
                    float x=Chapters::goal.x-px,y=Chapters::goal.y-py;
                    float turn=remainderf(atan2f(x,y)-yaw,6.2831853f);
                    unsigned steer=turn>.034f?Right:turn<-.034f?Left:0;
                    unsigned power=fabsf(turn)>.15f||x*x+y*y<sq(4+speed*speed/20)?Hand:Gas;
                    if(x*x+y*y<49)power=Hand;
                    storyTick(power|steer|Action,.05f);airFrames++;
                    if(j==6){render();hud();guide();if(s==63)shot("rc.rgb");}
                    if(!ready||notice&&!strcmp(notice,"FLIGHT RETRY"))break;
                }
                if(stage!=s+1){printf("Fail flight %d at %.1f %.1f z %.1f\n",s,px,py,foot);return 139;}
                continue;
            }
            if(Chapters::course){
                fseek(f,n*4,SEEK_CUR);
                for(int j=0;j<8000&&stage==s;j++){
                    float x=Chapters::goal.x-px,y=Chapters::goal.y-py;
                    float turn=remainderf(atan2f(x,y)-yaw,6.2831853f);
                    unsigned steer=turn>.034f?Right:turn<-.034f?Left:0;
                    unsigned power=fabsf(turn)>.15f||x*x+y*y<625?Hand:Gas;
                    if(power==Hand&&speed<4&&fabsf(turn)<.15f)power=Gas;
                    storyTick(power|steer,.05f);
                    if(!j){render();hud();guide();if(s==52)shot("boat.rgb");}
                    boatFrames++;
                    if(!ready||driver<0&&stage==s||notice&&!strcmp(notice,"TIME UP"))break;
                }
                if(stage!=s+1){printf("Fail boat %d at %.1f %.1f buoy %d\n",s,px,py,Chapters::buoy);return 105;}
                continue;
            }
            for(unsigned j=0;j<n;j++){
                int16 pt[2];if(fread(pt,2,2,f)!=2)return 84;
                float x=pt[0]+.5f,y=pt[1]+.5f;
                if(fabsf(px-x)>1.01f||fabsf(py-y)>1.01f||!moveTo(x,y))return 85;
                steps++;
                if(driver>=0){auto& a=actors[driver];a.x=x;a.y=y;a.z=foot;}
                if(passenger.active)updateActors(.4f);
            }
            if(driver>=0&&r.task!=Chapters::Race&&r.task!=Chapters::Drive&&r.task!=Chapters::Escort&&s!=155){
                driver=-1;speed=0;
            }
            render();hud();guide();held=0;
            if(s==54||s==121){
                useHeld=false;storyTick(Use,.05f);
                if(stage!=s+1||driver!=0||!Chapters::course)return 109;
                continue;
            }
            if(r.task==Chapters::Car){useCar();if(driver!=0)return 86;}
            if((r.task==Chapters::Drive||r.task==Chapters::Race)&&driver<0)return 87;
            if(s==205){
                Chapters::tick(Action,Action,.05f);
                if(Room::id!=13||Room::seconds<=0)return 212;
                for(int j=0;j<1199&&Room::id>=0;j++){
                    float dx=Room::aim(1)-Room::cursor;
                    storyTick(fabsf(dx)<5?Action:dx>0?Right:Left,.05f);
                }
                if(!Chapters::qualified||Room::id>=0)return 213;
            }
            if(s==155){speed=17;if(driver<0)return 214;}
            if(s==240&&cast[0].model!=Ped::igbudy3)return 215;
            if(s==242&&cast[0].model!=Ped::igsonny)return 216;
            if(r.task==Chapters::Photo){
                Chapters::tick(Action,Action,.05f);
                if(stage!=s)return 217;
            }
            for(int j=0;j<90&&stage==s&&ready;j++){
                shotFlash=max(0.f,shotFlash-.18f);punch=max(0.f,punch-.18f);
                Chapters::tick(Start|Action|Use|AimKey,Start|Action|Use,.18f);
            }
            if(stage!=s+1||!ready){printf("Fail %d %s %s %.1f %.1f %d hp %d gun %d ammo %d driver %d\n",s,r.title,error?error:"goal",px,py,remaining,health,equipped,bullets[equipped],driver);return 88;}
            if(!watch())return 92;
        }
        fclose(f);
        if(score!=325950||strcmp(passedName,"FIN_1")||progressMade!=56)return 89;
        printf("PASS 49 exterior chapters through %s, %u route steps, %d USD\n",passedName,steps,score);
        printf("PASS five boat legs, %u steering steps\n",boatFrames);
        printf("PASS %u flight legs, %u steering steps\n",flights,airFrames);
        if(flights!=10)return 140;
        if(!boatFrames)return 106;
        printf("Checked %u additional movies, %u calls, %u captions\n",movies,calls,lines);
        if(movies!=54||calls!=10||lines!=823)return 94;
        for(int s=Passed;s<=Chapters::finish;s++){
            restartStage(s);
            if(!ready||stage!=s)return 90;
        }
        restartStage(Passed+3);timeLeft=.01f;Chapters::tick(0,0,.1f);
        if(!ready||timeLeft<1||stage!=Passed+3)return 91;
        restartStage(117);Chapters::fuse=.01f;Chapters::tick(0,0,.1f);
        if(!ready||stage!=117||Chapters::fuse<15||!reservedCar)return 218;
        restartStage(239);Chapters::safeCash=2;Chapters::tick(0,0,.1f);
        if(stage!=239||Chapters::safeCash!=30000)return 219;
        puts("PASS Shootist range, photos, car ram, Publicity Tour fuse and finale safe");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"features")){
        if(!ready||!garageFile)return 60;
        for(int i=0;i<71;i++){
            if(!spawnVehicle(i)||!actors[1].active)return 61;
            auto& car=actors[1];
            box={};speed=0;
            for(int j=0;j<600;j++)dynamics(car,Gas,.02f);
            if(!isfinite(speed)||speed<=3||box.gear<1)return 62;
            for(int j=0;j<1000;j++)dynamics(car,Brake,.02f);
            if(speed>=0||speed< -10.01f)return 63;
            yaw=0;speed=0;render();
        }
        for(int i=0;i<5;i++){
            Actor car{};car.model=i;speed=0;box={};
            for(int j=0;j<250;j++)dynamics(car,Gas,.02f);
            printf("Model %d after 5s %.1f km/h, gear %d\n",i,speed*3.6,box.gear);
            if(speed<=5||!isfinite(speed))return 64;
            for(int j=0;j<30;j++)dynamics(car,Right|Hand,.02f);
            if(!isfinite(yaw)||!isfinite(speed))return 65;
        }
        for(auto code:codes){
            restartStage(Hotel);
            if(!applyCode(code)){printf("Code failed %s\n",code);return 66;}
            render();
            if(!ready||error)return 67;
        }
        health=5;typeKey(27);
        for(int k:{30,31,24,22,18,22,50,17})if(!typeKey(k))return 68;
        typeKey(41);if(health!=100||typing)return 69;
        if(!highJump||!pedInfo||!heliCars||!spiderCar)return 108;
        if(!noBed||waterLayers!=1)return 183;
        noBed=false;waterLayers=0;
        highJump=pedInfo=heliCars=spiderCar=false;
        hostile=riotMode=magnet=pickupGirl=armedWomen=flyingCars=flyingBoats=seaways=onlyWheels=false;restartStage(Hotel);
        paintOverride=0;script.hour=12;weather=0;
        for(int i=71;i<102;i++){
            if(!getModel(1,i)){printf("Fail extra vehicle %d\n",i);return 95;}
            actors[1]=place({px,py,foot},cars+1);
            driver=1;box={};speed=0;
            render();if(!ready||lastPose!=-2)return 96;
            if(i==71)shot("bike.rgb");
            if(i==88)shot("heli.rgb");
            driver=-1;render();
        }
        if(!applyCode("BIKE1")||applyCode("BIKE7")||!applyCode("AIR2")||applyCode("CAR72")||
           !applyCode("SPECIAL8")||applyCode("SPECIAL9"))return 97;
        restartStage(Hotel);
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        auto& p=actors[cars];p=place({px,py+1,foot},1);
        equipped=0;
        for(int i=0;i<3;i++){punch=0;civilians(Action,.1f);}
        if(!p.down||dropIndex!=1||wanted||!firstKill)return 70;
        for(int i=0;i<6;i++)civilians(0,.2f);
        if(!streetMoney||streetMoney!=score||drops[0].ttl>0)return 71;
        auto& second=actors[cars+1];second=place({px,py+1,foot},1);
        for(int i=0;i<3;i++){punch=0;civilians(Action,.1f);}
        if(!second.down||wanted!=1||firstKill||dropIndex!=2)return 70;
        int kept=score;restartStage(Ken2);
        if(score!=kept+100)return 72;
        restartStage(Hotel);fill_n(actors,ARRAY_SIZE(actors),Actor{});
        p=place({px,py+1,foot},0);actors[0]=place({px,py,foot},0);
        actors[0].parked=false;actors[0].speed=8;useCar();
        if(!thrown[0].active||driver!=0)return 73;
        drive(Gas,.04f);
        if(!p.down||dropIndex!=3||wanted||!firstKill)return 74;
        render();if(!roadView)return 75;driver=-1;render();
        if(roadView||!ready)return 76;
        for(int i=0;i<13;i++){
            if(!outfit(i))return 166;
            for(int k=0;k<128;k++){
                auto f=openData("action.bin");
                if(!bulkRead(f,pose,vertices*6,33280+(i*128+k)*8192))return 167;
                fclose(f);
                for(int v=0;v<vertices;v++)for(int j=0;j<3;j++)if(abs(pose[v][j])>12288)return 168;
            }
        }
        if(!outfit(0))return 169;
        restartStage(Hotel);bodyScale=1;script.hour=12;blast=0;showChase=false;
        for(int w=1;w<=32;w++){
            equipped=w;shotFlash=w>=12?.18f:0;punch=w<12?.29f:0;
            render();hud();
            if(!ready||heldModel!=w||!handMesh()[0].rgb||(w>1&&lastPose<64))return 170;
            if(w==22)shot("rifle.rgb");
        }
        shotFlash=punch=0;storyTick(Duck,.05f);render();hud();shot("duck.rgb");
        if(lastPose<176)return 171;
        storyTick(Kick,.05f);render();if(lastPose<72||lastPose>=80)return 172;
        punch=0;storyTick(Jump,.08f);render();if(lastPose<64||lastPose>=72)return 173;
        puts("PASS 1664 action frames, 32 held models, crouch, kick, jump");
        int scenes=0;
        for(int i=0;i<13;i++){
            dialogue(i);
            while(pageIndex>=0){
                int last=pageIndex;
                tick(0,.04f);
                if(!ready||!Voice::file)return 77;
                if(i!=11&&Voice::clipOffset&&Voice::clipStart==Voice::first)scenes++;
                if(i!=11&&(!Voice::video||!Voice::clipOffset))return 78;
                if(last==pageIndex)Voice::cursor=Voice::end-1;
                tick(0,.04f);
            }
        }
        printf("PASS %u codes, 71 extra vehicles, cash, pedestrians, carjacking, %d scenes\n",unsigned(ARRAY_SIZE(codes)),scenes);
        return scenes==14?0:79;
    }
    if(argc==2&&!strcmp(argv[1],"lua")){
        if(!ready||!Mods::vm)return 50;
        tick(Map,.1f);tick(0,.1f);
        printf("Lua %zu bytes, message %s\n",Mods::used,notice?notice:"");
        return Mods::vm&&notice&&!strcmp(notice,"MISSION MONEY 0 USD")?0:51;
    }
    if(argc==2&&!strcmp(argv[1],"invalid")){
        return ready&&!Mods::vm&&!Mods::used&&notice&&!strcmp(notice,"MOD LUA STOPPED")?0:52;
    }
    if(argc==2){
        printf("Directory %s stage %d score %d\n",dataDir?dataDir:"none",stage,score);
        int bonus=stage>Passed?Chapters::r.cash+(stage==Chapters::finish?Chapters::r.amount:0):0;
        return ready&&stage==atoi(argv[1])&&score==streetMoney-expenses+bonus+(stage>=Passed?3450:stage>=Cortez3?2450:stage>=Cortez2?1950:stage>=Cortez1?1700:stage>=Ken4?700:stage>=Ken3?300:stage>=Ken2?100:0)?0:30;
    }
    if(!loaded||!initialDone||strcmp(script.name,"MAIN")||script.missionCount!=97||script.hour!=22||vars[23]!=250)return 1;
    shot("spawn.rgb");
    float clockBefore=minutePart,initialY=py;
    tick(Pause,0);shot("pause.rgb");
    tick(0,0);tick(Brake,1);tick(0,0);tick(Start,1);
    if(pausePage!=1||py!=initialY||minutePart!=clockBefore)return 55;
    tick(0,0);tick(Pause,0);tick(0,0);tick(Pause,0);tick(0,0);
    if(pausePage!=-1||pageIndex!=-1)return 56;
    for(int model:{366,368}){
        int found=0;
        for(int i=0;i<pickCount;i++)if(pickups[i].model==model&&pickups[i].kind>=0)found++;
        printf("SCM supplies model %d: %d\n",model,found);
        if(!found)return 57;
        for(int i=0;i<pickCount;i++)if(pickups[i].model==model&&pickups[i].kind>=0){
            float x=px,y=py,z=foot;
            px=pickups[i].pos.x;py=pickups[i].pos.y;foot=pickups[i].pos.z;
            health=80;armour=0;supplies(.1f);
            if((model==366?health:armour)!=100||respawn[i]<=0)return 58;
            px=x;py=y;foot=z;armour=0;health=100;noticeTime=respawn[i]=0;break;
        }
    }
    if(!ready||numMarkers!=10||gangVehicle[4]!=215)return 3;
    if(numRestarts[2]!=8||script.spawn[0]!=83.f||scalar(vars[94])!=0.015625f)return 4;
    tick(TimeKey,0);shot("day.rgb");if(script.hour!=12)return 23;
    for(int i=0;i<8;i++){
        tick(Right,.2f);
        char path[20];snprintf(path,sizeof path,"turn%d.rgb",i);shot(path);
    }
    tick(Reset,0);
    tick(TimeKey,0);shot("evening.rgb");if(script.hour!=18)return 24;
    tick(0,0);tick(TimeKey,0);tick(0,0);tick(TimeKey,0);
    for(int i=0;i<15;i++)tick(Gas,.1f);
    shot("walk.rgb");printf("Walking %f,%f\n",px,py);
    for(int i=0;i<15;i++)tick(Gas|Hand,.1f);
    shot("run.rgb");printf("Running %f,%f\n",px,py);
    tick(Map,0);shot("test.rgb");
    if(!ready||roadOps[0]!=16||roadOps[1]!=31)return 5;
    if(script.cmd!=COMMAND_LOCATE_PLAYER_ANY_MEANS_3D||keyCount!=79||propertyCount!=15||garageCount!=21||waits!=3)return 6;
    if(fabsf(py-script.spawn[1]-9.09f)>.04f||motion!=2||path.used!=5||roadChanges[0]!=208||roadChanges[1]!=1083)return 7;
    tick(Reset,0);if(px!=script.spawn[0]||py!=script.spawn[1]||motion!=0)return 8;
    tick(Use,0);if(driver<0)return 11;
    shot("drive.rgb");
    tick(Use|Gas|Right,.15f);if(driver<0||!speed||!actors[driver].roll||actors[driver].steer<=0)return 12;
    tick(0,0);tick(Use,0);if(driver>=0)return 13;
    for(int i=0;i<4;i++)tick(Right,.2f);
    shot("wheels.rgb");
    for(int k=0;k<32;k++){
        resetPosition();yaw=k*.19634954f;
        for(int j=0;j<90;j++){
            walk(Gas|Hand,.2f);
            if(elevation(px,py)==noFloor||currentCell!=cellFor(px,py)){
                printf("Left map on route %d at %.3f %.3f\n",k,px,py);return 9;
            }
        }
    }
    for(int i=0;i<64;i++){
        motion=i/16;phase=i%16;
        if(!readPose())return 10;
    }
    if(cellLoads<10)return 14;
    tick(Reset,0);tick(0,0);tick(Pause,0);tick(0,0);tick(Brake,0);tick(0,0);tick(Start,0);
    if(pausePage!=1||mapExtras)return 254;
    shot("map.rgb");tick(0,0);tick(Pause,0);tick(0,0);tick(Pause,0);tick(0,0);
    tick(Start,0);if(pageIndex>=0)return 253;
    dialogue(0);for(int i=0;i<35;i++)tick(0,.04f);
    shot("intro.rgb");tick(Hand,0);tick(0,0);
    auto f=fopen("routes.test","rb");if(!f)return 15;
    for(int s=0;s<Passed;s++){
        uint32 n;if(fread(&n,4,1,f)!=1)return 16;
        for(unsigned i=0;i<n;i++){
            int16 p[2];if(fread(p,2,2,f)!=2)return 17;
            float x=p[0]+.5f,y=p[1]+.5f;
            // A blow can displace the player between the recorded route samples.
            float reach=body.hit>0?1.18f:1.01f;
            if(fabsf(px-x)>reach||fabsf(py-y)>reach||!moveTo(x,y)){
                printf("Route %d step %u at %f %f to %f %f\n",s,i,px,py,x,y);return 18;
            }
            if(stage==s){
                unsigned combat=s==LanceCar?Action:0;
                storyTick(combat,.2f);if(stage==s)storyTick(combat,.2f);
                auto capture=[&](const char* path,float angle){
                    yaw=atan2f(goals[s].x-px,goals[s].y-py)-angle;
                    tick(0,0);shot(path);
                };
                if(s==Chef&&i+4==n)capture("chef.rgb",.63f);
                if(s==LanceCar&&i+6==n)capture("lance.rgb",.55f);
                if(s==JuryA&&i+5==n)capture("jury.rgb",.45f);
                if(s==Vans&&i==11)capture("riot.rgb",.33f);
                if(s==Courier&&i+5==n)capture("courier.rgb",.59f);
                if(s==Defend)capture("diaz.rgb",.25f);
                bool inRange=false;
                if(s==Workers||s==Vans)for(auto& a:cast)if(a.active&&distance2(a,px,py)<(s==Vans?10.f:4.84f))inRange=true;
                if(inRange||i+1==n){
                    if(s==LanceCar){
                        storyTick(Use,0);
                        if(driver!=0||stage!=Ammo||!aboard)return 31;
                        storyTick(0,0);storyTick(Use,0);
                        if(driver!=-1||!moveTo(x,y))return 32;
                    }else if(s==Respray){
                        actors[0]=place(goals[s],0);actors[0].x=x;actors[0].y=y;actors[0].z=foot;
                        storyTick(Use,0);if(driver<0||stage!=Cortez2)return 41;
                        storyTick(0,0);storyTick(Use,0);if(driver>=0||!moveTo(x,y))return 42;
                    }else if(s==Cortez3)storyTick(Start,0);
                    else for(int hit=0;hit<17&&stage==s;hit++){
                        if(s==Workers||s==Vans){
                            bool close=false;
                            for(auto& a:cast)if(a.active&&distance2(a,px,py)<(s==Vans?10.f:4.84f))close=true;
                            if(!close)break;
                        }
                        storyTick(Action,.2f);
                    }
                }
            }
            if(!ready||stage<s){printf("Story error: %s stage %d at %f %f\n",error?error:notice,stage,px,py);return 19;}
        }
        printf("Stage %d at %.1f %.1f, %d cell loads\n",stage,px,py,cellLoads);
        if(stage!=s+1){printf("Goal %d remaining %d hp %d %s\n",s,remaining,health,error?error:"");return 20;}
        if(pageIndex>=0){storyTick(Hand,0);storyTick(0,0);}
        tick(0,0);
        if(stage==Yacht){shot("suit.rgb");if(vertices!=1294)return 21;}
        if(stage==Club)shot("escort.rgb");
        if(stage==Ken2&&(score!=100||progressMade!=1||vars[missionFlag/4]||strcmp(passedName,"LAW_1")))return 22;
        if(stage==Ken3&&(score!=300||progressMade!=2||vars[missionFlag/4]||strcmp(passedName,"LAW_2")))return 33;
        if(stage==Ken4&&(score!=700||progressMade!=3||vars[missionFlag/4]||strcmp(passedName,"LAW_3")))return 34;
        if(stage==Workers&&vertices!=1056)return 35;
        if(stage==Cortez1&&(score!=1700||progressMade!=4||vars[missionFlag/4]||strcmp(passedName,"LAW_4")))return 36;
        if(stage==Cortez2&&(score!=1950||progressMade!=5||vars[missionFlag/4]||strcmp(passedName,"COL_1")))return 43;
        if(stage==Cortez3&&(score!=2450||progressMade!=6||vars[missionFlag/4]||strcmp(passedName,"COL_2")))return 44;
    }
    fclose(f);shot("passed.rgb");
    if(score!=3450||progressMade!=7||vars[missionFlag/4]||strcmp(passedName,"COL_3"))return 45;
    for(int s:{Gonzalez,Courier,Defend,Thief}){
        restartStage(s);timeLeft=.01f;storyTick(0,.2f);
        if(stage!=(s==Gonzalez?Cortez1:s==Courier?Cortez2:Cortez3))return 46;
    }
    for(int i=0;i<=Passed;i++){
        restartStage(i);
        if(!ready||stage!=i){printf("Restart %d: %s\n",i,error?error:"");return 37;}
    }
    restartStage(LanceCar);passenger.x=px-40;storyTick(0,.1f);
    if(stage!=Ken2||passenger.active||score!=100)return 38;
    restartStage(JuryA);driver=0;speed=6;cast[1].x=px;cast[1].y=py;storyTick(0,0);
    if(stage!=Ken3||score!=300)return 39;
    restartStage(Chef);cast[0].x=px;cast[0].y=py;
    for(int i=0;i<80&&stage==Chef;i++)storyTick(0,.2f);
    if(stage!=Ken2||score!=100)return 40;
    restartStage(Club);
    if(!ready||!passenger.active)return 25;
    passenger.x=px-40;storyTick(0,.1f);
    if(stage!=Ken||passenger.active||vertices!=1153)return 26;
    restartStage(Passed);checkpoint();
    puts("PASS: LAW_1..4, COL_1..3, routes, driving, clothing, escort, failures, retries and rewards");
}
