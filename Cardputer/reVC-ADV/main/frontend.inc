#include "interface.inc"
static constexpr uint16 rgb(int r,int g,int b){
    unsigned n=(r>>3)<<11|(g>>2)<<5|(b>>3);
    return uint16(n>>8|n<<8);
}
constexpr uint16 pink=rgb(255,97,186),cyan=rgb(118,237,239),mint=rgb(90,222,175);
static void loadLanguage(){
    auto fp=openData("advlng.cfg");
    if(!fp)return;
    uint32 value;
    bool en=bulkRead(fp,&value,4,0)&&!memcmp(&value,"VCEN",4);
    fclose(fp);
    english=en&&readEnglish(&value,4,0);
}
static void switchLanguage(){
    uint32 value;
    if(!english&&!readEnglish(&value,4,0)){message("CHECK ENGLISH BIN");return;}
    english=!english;
    if(pageIndex>=1024){
        if(!Voice::extendedPage())memset(caption,0,sizeof caption);
    }else if(pageIndex>=0)showPage();
#if (defined(ESP_PLATFORM) && !defined(VC_PROBE)) || defined(TEST_SAVE)
    auto fp=openData("advlng.cfg","wb");
    bool ok=fp&&fwrite(english?"VCEN":"VCRU",1,4,fp)==4;
    if(fp&&fclose(fp))ok=false;
    if(!ok)message("LANGUAGE NOT SAVED");
#endif
}
static void icon(int x,int y,int w,int h,const uint8_t* src,const uint16* palette){
    for(int j=0,k=0;j<h;j++)for(int i=0;i<w;i++,k++){
        int c=(src[k>>1]>>(4*(k&1)))&15;
        if(c)screen[y+j][x+i]=palette[c];
    }
}
// Pause owns scratch until gameplay or the cutscene resumes. Keep the menu
// there across key presses; entering pause again always reloads it.
static Core::Menu& menuArt=*reinterpret_cast<Core::Menu*>(scratch.tiles);
static_assert(sizeof menuArt<=sizeof scratch.tiles);
static bool menuLoaded;
static void label(int x,int y,int id,uint16 color){
    uint8_t en[252];
    auto mask=english&&readEnglish(en,sizeof en,512+id*sizeof en)?en:id==7?label7:menuArt.labels[id];
    for(int shade=1;shade>=0;shade--)for(int j=0;j<18;j++)for(int i=0;i<112;i++)
        if(mask[j*14+i/8]&(128>>(i&7)))screen[y+j+shade][x+i+shade]=shade?0:color;
}
static void shadowText(int x,int y,const char* s,uint16 color=0xffff){
    text(y+1,s,0,x+1);text(y,s,color,x);
}
void loading(int percent){
    static bool art=false;
    if(!art){
        memset(screen,0,sizeof screen);
        if(dataDir){
            auto fp=openData("front.bin");uint32 h;
            art=bulkRead(fp,&h,4,0)&&!memcmp(&h,"VCF1",4)&&bulkRead(fp,screen[3],51840,512);
            if(fp)fclose(fp);
        }
        if(!art){
            // The graph uses scratch during INITIAL. Stage the fallback logo
            // below its final position and clear those rows before display.
            auto tmp=reinterpret_cast<Core::Menu*>(screen[80]);
            if(Core::block(tmp,sizeof *tmp,Core::menuSector,Core::menuIndex))
                icon(73,32,94,46,tmp->logo,vcLogoColors);
            else text(52,"REVC",pink,108);
            memset(screen[80],0,sizeof *tmp);
        }
    }
    label(7,113,7,pink);
    for(int j=119;j<125;j++){
        fill_n(screen[j]+102,130,rgb(75,35,67));
        fill_n(screen[j]+102,130*clamp(percent,0,100)/100,pink);
    }
}
static void weaponIcon(){
    static int last;
    static uint16 image[160];
    if(last!=equipped){
        auto fp=openData("front.bin");
        bool ok=bulkRead(fp,image,320,52352+(equipped-1)*320);
        if(fp)fclose(fp);
        if(!ok){icon(212,4,24,24,icon_fist,icon_fistColors);last=0;return;}
        last=equipped;
    }
    icon(212,4,24,24,reinterpret_cast<uint8_t*>(image+16),image);
}
static int pausePage=-1,selection,option;
static bool mapExtras;
static bool hudOn=true,radarOn=true,tipsOn=true,fpsOn=true,effectsOn=true;
static void pauseScreen(){
    if(pausePage==1){overview(mapExtras);return;}
    if(!menuLoaded){
        menuLoaded=Core::block(&menuArt,sizeof menuArt,Core::menuSector,Core::menuIndex);
        if(!menuLoaded){bootError("Core menu");return;}
    }
    for(int y=0;y<135;y++)for(int x=0;x<240;x++){
        bool speck=(menuArt.noise[(y%64)*8+(x%64)/8]>>(x&7))&1;
        screen[y][x]=speck?rgb(37,44,74):rgb(26,29,53);
    }
    icon(138,6,94,46,menuArt.logo,vcLogoColors);
    label(10,8,6,pink);
    char line[36];
    if(!pausePage){
        for(int i=0;i<6;i++){
            int y=32+14*i;
            if(i==selection){
                for(int j=0;j<5;j++)fill_n(screen[y+3+j]+7,4-abs(j-2),pink);
            }
            label(15,y,i,i==selection?pink:cyan);
        }
        snprintf(line,sizeof line,"%02d  %02d",script.hour,script.minute);
        shadowText(170,69,line,cyan);screen[71][184]=screen[74][184]=cyan;
        snprintf(line,sizeof line,"%d USD",score);shadowText(159,84,line,mint);
    }else{
        label(12,32,pausePage,cyan);
        if(pausePage==2){
            snprintf(line,sizeof line,"MISSIONS  %d    JOBS  %d",progressMade,completedJobs);shadowText(15,57,line);
            snprintf(line,sizeof line,"CASH %d USD   HP %d",score,health);shadowText(15,69,line,mint);
            snprintf(line,sizeof line,"JUMPS %d  STORES %d  IMPORTS %d",jumpCount(),__builtin_popcount(stats.shops),__builtin_popcount(stats.imports));shadowText(15,81,line,pink);
            snprintf(line,sizeof line,"PACKAGES  %d    PROPERTY  %d",hiddenCount,propertyOwned);shadowText(15,93,line);
            shadowText(15,106,stage<Passed?objectives[stage]:stage<Chapters::finish?Chapters::r.title:"FREE ROAM",cyan);
            snprintf(line,sizeof line,"RAMPAGES %d  TRIALS %d",Ramp::count(),__builtin_popcount(wonTrials)+(int)__builtin_popcount(achievements&15));
            shadowText(15,46,line);
            snprintf(line,sizeof line,"TAXI %d  MED %d  FIRE %d  ICE %d",taxiFares,int(medicDone),!!(achievements&128),int(iceDone));
            shadowText(15,116,line,mint);
        }else if(pausePage==3){
            const char* help[]={"WASD MOVE  WW RUN  SPACE BRAKE J JUMP","F CAR  E ACT  Q G GUN  K RELOAD","ENTER TALK  ESC MAP  P SAVE  R RETRY","Z BUY STORE  T TIME  Y JOB  H HORN","BACKSLASH CHEAT CODE  ENTER APPLY"};
            for(int i=0;i<5;i++)shadowText(15,49+11*i,help[i]);
            shadowText(15,104,"C DUCK  X KICK  MAP G MORE  I DOOR");
            shadowText(15,114,"V CAMERA   HOLD B TO AIM");
        }else if(pausePage==4){
            const char* names[]={"FAST","FPS","VOICE","HUD","RADAR","TIPS","SFX"};
            bool flags[]={fastMode,fpsOn,Voice::sound,hudOn,radarOn,tipsOn,effectsOn};
            for(int i=0;i<7;i++){
                snprintf(line,sizeof line,"%-10s %s",names[i],flags[i]?"ON":"OFF");
                shadowText(15,48+i*9,line,i==option?pink:0xffff);
            }
            shadowText(15,111,english?"LANGUAGE   ENGLISH":"LANGUAGE   RUSSIAN",option==7?pink:0xffff);
        }else shadowText(15,64,"ENTER  RESTART CHECKPOINT",pink);
    }
    if(pausePage!=2)shadowText(10,123,"W S   ENTER SELECT   ESC BACK",cyan);
}
static bool pauseInput(unsigned keys){
    static unsigned old;
    unsigned press=keys&~old;old=keys;
    if(pausePage<0&&!(press&Pause))return false;
    if(pausePage<0){pausePage=selection=0;menuLoaded=false;}
    else if(press&Pause)pausePage=pausePage?0:-1;
    else if(!pausePage){
        if(press&Gas)selection=(selection+5)%6;
        if(press&Brake)selection=(selection+1)%6;
        if(press&Start){pausePage=selection?selection:-1;mapExtras=false;}
    }else if(pausePage==1&&(press&NextWeapon)){
        mapExtras=!mapExtras;
    }else if(pausePage==4){
        if(press&Gas)option=(option+7)%8;
        if(press&Brake)option=(option+1)%8;
        if(press&(Left|Right|Start)){
            if(option==7)switchLanguage();
            else{
                bool& flag=option==0?fastMode:option==1?fpsOn:option==2?Voice::sound:option==3?hudOn:option==4?radarOn:option==5?tipsOn:effectsOn;
                flag=!flag;
            }
        }
    }else if(press&Start){
        if(pausePage==5&&(press&Start)){restartStage(stage);pausePage=-1;}
        else pausePage=0;
    }
    held=keys;
    if(pausePage<0)return false;
    Voice::background=false;
    if(press)pauseScreen();
    return true;
}
static void digits(int x,int y,const char* str,uint16 color){
    for(;*str;str++,x+=6){
        int id=*str==':'?10:*str=='$'?11:*str-'0';
        if(id<0||id>11)continue;
        for(int shade=1;shade>=0;shade--)for(int j=0;j<8;j++)for(int i=0;i<5;i++)
            if(hudDigits[id*8+j]&(1<<i))screen[y+j+shade][x+i+shade]=shade?0:color;
    }
}
static void hud(){
    char line[22];
    if(radarOn&&Room::id<0){
        miniMap();
        icon(3,96,36,36,disc,discColors);
        icon(17,94,8,8,radar_north,radar_northColors);
        for(auto& s:stores)if(sq(s.x-px)+sq(s.y-py)<52*52)
            dot(21+roundf((s.x-px)/4),114-roundf((s.y-py)/4),1,0x1ff8);
        auto blip=[](float x,float y,uint16 color){
            if(sq(x-px)+sq(y-py)<52*52)dot(21+roundf((x-px)/4),114-roundf((y-py)/4),1,color);
        };
        if(wanted&&patrol>=0)blip(actors[patrol].x,actors[patrol].y,int(signalClock*5)%2?0x00f8:0x1f00);
        if(wanted&&actors[officer].active&&actors[officer].model==15)
            blip(actors[officer].x,actors[officer].y,0x1f00);
        if(driver>=0){
            for(int i=0;i<36;i++)if(!jumped(i))blip(stuntJumps[i].x,stuntJumps[i].y,0xe0ff);
            blip(importBay.x,importBay.y,mint);
        }else{
            for(auto p:foodStops)blip(p.x,p.y,cyan);
            for(auto& d:doors)blip(d.x,d.y,pink);
            for(int i=0;i<12;i++)if(!(stats.shops&(1u<<i)))blip(shopkeepers[i].x,shopkeepers[i].y,0x1f00);
        }
        for(int i=0;i<35;i++){
            auto& r=rampages[i];
            if(!Ramp::passed(i)&&sq(r.x-px)+sq(r.y-py)<52*52)
                dot(21+roundf((r.x-px)/4),114-roundf((r.y-py)/4),1,0x1f00);
        }
        for(int i=0;i<pickCount;i++){
            auto& p=pickups[i];
            if((found(i)&&!(p.kind==-3&&p.model<8&&income[p.model]>=1))||respawn[i]>0||p.kind==-2)continue;
            float x=p.pos.x-px,y=p.pos.y-py;
            if(x*x+y*y<52*52)dot(21+roundf(x/4),114-roundf(y/4),1,p.kind==-1?0xffff:p.kind==-3?mint:p.model==368?cyan:pink);
        }
    }
    if(!hudOn)return;
    snprintf(line,sizeof line,"%02d:%02d",script.hour,script.minute);
    digits(179,4,line,cyan);
    snprintf(line,sizeof line,"$%08d",clamp(score,0,99999999));
    digits(155,14,line,mint);
    snprintf(line,sizeof line,"%03d",clamp(health,0,999));
    digits(191,24,line,pink);
    if(armour){
        snprintf(line,sizeof line,"%03d",armour);digits(160,24,line,cyan);
        for(int j=0;j<7;j++){
            int r=j<4?3:6-j;
            for(int i=-r;i<=r;i++)screen[24+j][154+i]=cyan;
        }
    }
    constexpr uint8_t heart[]={54,127,127,127,62,28,8},star[]={8,28,127,62,28,54,34};
    for(int n=-1;n<6;n++){
        int x=n<0?182:162+n*8,y=n<0?24:35;
        uint16 col=n<0?pink:n<max(wanted,stage==Respray?min(2,script.wanted):0)?rgb(255,228,93):rgb(63,87,104);
        for(int shade=1;shade>=0;shade--)for(int j=0;j<7;j++)for(int i=0;i<7;i++)
            if((n<0?heart:star)[j]&(1<<i))screen[y+j+shade][x+i+shade]=shade?0:col;
    }
    if(Room::seconds>0)return;
    if(stage>=Deal&&stage<=Diaz){
        icon(212,4,24,24,icon_ruger,icon_rugerColors);
        snprintf(line,sizeof line,"%02d",ammo);digits(218,30,line,0xffff);
        if((stage==Defend||stage==Thief)&&driver<0){
            dot(139,58,2,0);dot(139,58,1,0xffff);dot(139,58,0,0);
        }
    }else if(equipped){
        weaponIcon();
        shadowText(234-strlen(weapons[equipped].name)*6,45,weapons[equipped].name);
        if(equipped>=12){
            if(Ramp::current>=0)shadowText(212,29,"MAX",cyan);
            else{snprintf(line,sizeof line,"%04d",bullets[equipped]);digits(212,29,line,0xffff);}
            if(reloadTime>0)shadowText(199,55,"RELOAD",pink);
            else if(equipped>=16&&clipWeapon==equipped){
                snprintf(line,sizeof line,"%03d",rounds);digits(218,37,line,cyan);
            }
            if(!zoom)dot(139,58,1,0xffff);
        }
    }else if(stage==JuryA||stage==JuryB)icon(212,4,24,24,icon_hammer,icon_hammerColors);
    else if(stage==Gonzalez)icon(212,4,24,24,icon_chnsaw,icon_chnsawColors);
    else icon(212,4,24,24,icon_fist,icon_fistColors);
    if(zoom){
        for(int i=4;i<=(zoom==4?34:10);i++)for(int k:{-1,1}){
            dot(120+k*i,51,0,0);dot(120,51+k*i,0,0);
            if(zoom==4&&i%8==0){dot(120+k*i,51,1,0);dot(120,51+k*i,1,0);}
        }
        dot(120,51,1,0);dot(120,51,0,equipped==28?0x00f8:0xffff);
    }
    const char* zone="VICE CITY";
    for(auto& d:districts)if(px>=d.l&&px<=d.r&&py>=d.b&&py<=d.t)zone=d.name;
    if(Room::id<0)shadowText(235-6*strlen(zone),99,zone,pink);
    if(showChase){snprintf(line,sizeof line,"CHASE %d",wanted?int(chaseTime):0);shadowText(5,28,line,cyan);}
    if(smoking&&driver<0)for(int i=0;i<7;i++)dot(130+int(sinf(phase+i*.5f)*2),58-i*2,0,0x59ce);
    if(blast>0)for(int i=0;i<80;i++)dot((i*73)%240,80+int(sinf(i)*blast*90),2,i%2?0xe0ff:0x00fc);
    if(driver>=0&&driver<cars){
        constexpr const char* carNames[]={"ADMIRAL","OCEANIC","SENTINEL","INFERNUS","SPAND"};
        int m=actors[driver].model;
        int damage=actors[driver].hits;
        if(damage){
            snprintf(line,sizeof line,"CAR %d",max(0,100-damage/10));
            shadowText(4,73,line,damage>650?pink:mint);
            if(damage>600)for(int i=0;i<13;i++)dot(120+int(sinf(signalClock*7+i)*4),65-(i+int(signalClock*23))%23,1,0x1084);
        }
        shadowText(185,110,m<cars?carNames[m]:fleet[m-cars].name,mint);
    }
}
