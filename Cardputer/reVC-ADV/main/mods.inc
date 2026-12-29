// One optional text script on the card. Only game-facing calls are exposed.
#include <cstdlib>
extern "C" {
#include "lua/lua.h"
#include "lua/lauxlib.h"
}
namespace Mods {
static lua_State* vm;
static size_t used;
static unsigned keys;
static int delay;
static bool started;
static char line[39];
static void* allocate(void*,void* p,size_t old,size_t n){
    if(!p)old=0;
    if(!n){free(p);used-=old;return nullptr;}
    if(n>20480-used+old)return nullptr;
    void* q=realloc(p,n);
    if(q)used=used-old+n;
    return q;
}
static int sleepFrame(lua_State* L){
    delay=clamp(int(luaL_checkinteger(L,1)),0,3600000);
    return lua_yield(L,0);
}
static int key(lua_State* L){
    constexpr int codes[]={87,83,65,68,32,13,27,9,82,70,77,84,69,71,81,80,90,72,89,74,75,67,88,73,86,66};
    int k=luaL_checkinteger(L,1);
    unsigned mask=0;
    for(unsigned i=0;i<ARRAY_SIZE(codes);i++)if(k==codes[i])mask|=1u<<i;
    lua_pushboolean(L,(keys&mask)!=0);return 1;
}
static int show(lua_State* L){
    const char* text=luaL_checkstring(L,1);
    int ms=luaL_optinteger(L,2,2000);
    snprintf(line,sizeof line,"%.38s",text);
    message(line);noticeTime=clamp(ms,0,10000)*.001f;return 0;
}
static int timeOfDay(lua_State* L){
    lua_pushinteger(L,script.hour);lua_pushinteger(L,script.minute);return 2;
}
static int setTime(lua_State* L){
    int h=luaL_checkinteger(L,1),m=luaL_checkinteger(L,2);
    if(unsigned(h)>=24||unsigned(m)>=60)return luaL_error(L,"time");
    script.hour=h;script.minute=m;minutePart=0;return 0;
}
static int position(lua_State* L){
    lua_pushnumber(L,px);lua_pushnumber(L,py);lua_pushnumber(L,foot);return 3;
}
static int inCar(lua_State* L){lua_pushboolean(L,driver>=0);return 1;}
static int money(lua_State* L){lua_pushinteger(L,score);return 1;}
static int hp(lua_State* L){lua_pushinteger(L,health);return 1;}
static int vest(lua_State* L){lua_pushinteger(L,armour);return 1;}
static int stars(lua_State* L){lua_pushinteger(L,wanted);return 1;}
static int setHP(lua_State* L){health=clamp(int(luaL_checkinteger(L,2)),1,maxHealth());return 0;}
static int setVest(lua_State* L){armour=clamp(int(luaL_checkinteger(L,2)),0,maxArmour());return 0;}
static int clearStars(lua_State*){clearWanted();return 0;}
static int vehicle(lua_State* L){lua_pushinteger(L,driver+1);return 1;}
static int carSpeed(lua_State* L){lua_pushnumber(L,driver<0?0:fabsf(speed));return 1;}
static int carHealth(lua_State* L){lua_pushinteger(L,driver<0?0:max(0,1000-actors[driver].hits));return 1;}
static int fixCar(lua_State*){if(driver>=0)actors[driver].hits=0;return 0;}
static int weatherNow(lua_State* L){lua_pushinteger(L,weather);return 1;}
static int setSky(lua_State* L){weather=clamp(int(luaL_checkinteger(L,1)),0,4);return 0;}
static int down(lua_State* L){lua_pushboolean(L,health<=0);return 1;}
static int mission(lua_State* L){lua_pushinteger(L,progressMade);return 1;}
static int cheat(lua_State* L){lua_pushboolean(L,applyCode(luaL_checkstring(L,1)));return 1;}
static int init(lua_State* L){
    lua_register(L,"wait",sleepFrame);
    lua_register(L,"isKeyDown",key);
    lua_register(L,"printStringNow",show);
    lua_register(L,"getTimeOfDay",timeOfDay);
    lua_register(L,"setTimeOfDay",setTime);
    lua_register(L,"getCharCoordinates",position);
    lua_register(L,"isCharInAnyCar",inCar);
    lua_register(L,"getPlayerMoney",money);
    lua_register(L,"getCharHealth",hp);
    lua_register(L,"setCharHealth",setHP);
    lua_register(L,"getCharArmour",vest);
    lua_register(L,"setCharArmour",setVest);
    lua_register(L,"storeWantedLevel",stars);
    lua_register(L,"clearWantedLevel",clearStars);
    lua_register(L,"storeCarCharIsInNoSave",vehicle);
    lua_register(L,"getCarSpeed",carSpeed);
    lua_register(L,"getCarHealth",carHealth);
    lua_register(L,"fixCar",fixCar);
    lua_register(L,"getCurrentWeather",weatherNow);
    lua_register(L,"forceWeatherNow",setSky);
    lua_register(L,"isCharDead",down);
    lua_register(L,"getMissionsPassed",mission);
    lua_register(L,"applyCheat",cheat);
    lua_pushinteger(L,1);lua_setglobal(L,"PLAYER_PED");
    lua_pushinteger(L,0);lua_setglobal(L,"PLAYER_HANDLE");
    return 0;
}
static void stop(bool bad){
    if(vm)lua_close(vm);
    vm=nullptr;
    if(bad)message("MOD LUA STOPPED");
}
static void budget(lua_State* L,lua_Debug*){luaL_error(L,"instruction limit");}
static void start(){
    FILE* f=openData("mod.lua");
    if(!f)return;
    // Load before the first render, reusing the otherwise empty raster buffer.
    auto buf=reinterpret_cast<char*>(scratch.tiles);
    size_t n=fread(buf,1,4097,f);bool ok=n&&n<=4096&&!ferror(f);
    fclose(f);
    if(ok)vm=lua_newstate(allocate,nullptr);
    if(!vm){stop(true);return;}
    lua_pushcfunction(vm,init);
    if(lua_pcall(vm,0,0,0)!=LUA_OK||luaL_loadbufferx(vm,buf,n,"@mod.lua","t")!=LUA_OK){
        stop(true);return;
    }
    lua_sethook(vm,budget,LUA_MASKCOUNT,5000);
}
static void run(unsigned input,float dt){
    if(!vm)return;
    keys=input;
    delay-=int(clamp(dt,0.f,1.f)*1000);
    if(delay>0)return;
    int results=0;
    int status=lua_resume(vm,nullptr,0,&results);
    if(status==LUA_OK&&!started){
        started=true;lua_settop(vm,0);
        if(lua_getglobal(vm,"main")==LUA_TFUNCTION)status=lua_resume(vm,nullptr,0,&results);
    }
    if(status!=LUA_YIELD)stop(status!=LUA_OK);
}
}
