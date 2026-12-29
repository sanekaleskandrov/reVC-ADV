// The Ocean View lobby shares world coordinates with the exterior IPL.
// Stream its near geometry into the skyline and centre-detail caches;
// ordinary street cells remain available on both sides of the doorway.
#include "doors.inc"
namespace Room {
struct Block{uint8_t walk[4096],tiles[72][64];PackedFace mesh[448];};
static_assert(sizeof(Block)<=sizeof(DistantGrid)&&sizeof(FastCell)>=150*32);
static Block* block;
static float x,y,heading;
static int count;
static int loadedBytes;
static float outsideX,outsideY,outsideZ;
constexpr float threshold=230.5f;
constexpr int baseSize=4096+6080+4608,previewSize=baseSize+724*32;
static void releaseLobby(){
    lobby=false;loadedBytes=0;block=nullptr;centerTag=0;
    if(skyline)skyline=new(static_cast<void*>(skyline)) DistantGrid{};
}
static int target,points,shots;
static float seconds,cursor;
static void startRange(){
    seconds=60;points=target=0;shots=100;cursor=110;motion=0;crouched=false;
    shotFlash=0;zoom=0;
}
static void close(){
    if(!block)return;
    if(lobby){
        if(id==0){px=outsideX;py=outsideY;foot=outsideZ;motion=0;body={};}
        id=-1;releaseLobby();return;
    }
    yaw=heading;motion=0;id=-1;block=nullptr;seconds=0;body={};
    skyline=new(static_cast<void*>(skyline)) DistantGrid{};
    for(auto p:cacheCells)if(p)new(static_cast<void*>(p)) FastCell{};
    centerTag=0;
}
static bool enter(int which){
    if(!skyline||unsigned(which)>=ARRAY_SIZE(doors)||driver>=0)return false;
    auto fp=openData("rooms.bin");
    if(!fp)return false;
    struct Header{uint32 magic;uint16 n;uint8_t i,j;int16 angle;} h;
    long off=81920*which;
    bool ok=bulkRead(fp,&h,10,off)&&!memcmp(&h,"VCR2",4)&&h.n>0&&h.n<=2074&&h.i<64&&h.j<64;
    if(!ok){fclose(fp);return false;}
    if(lobby){
        if(id==0){px=outsideX;py=outsideY;foot=outsideZ;}
        releaseLobby();
    }
    if(!block){heading=yaw;block=new(static_cast<void*>(skyline)) Block;}
    count=0;
    ok=bulkRead(fp,block->walk,4096,off+512)&&block->walk[h.j*64+h.i]&&
       bulkRead(fp,centerTiles,sizeof(CenterTiles))&&bulkRead(fp,block->tiles,4608);
    auto readFaces=[&](void* target,int limit){
        int n=min(limit,h.n-count);
        if(n&&ok)ok=bulkRead(fp,target,32*n);
        count+=n;
    };
    readFaces(block->mesh,448);readFaces(centerFaces,276);
    for(auto& p:cacheCells){
        if(count==h.n||!ok)break;
#ifdef ESP_PLATFORM
        if(!p&&heap_caps_get_free_size(MALLOC_CAP_8BIT)<sizeof(FastCell)+7250)continue;
#endif
        if(!p)p=(FastCell*)malloc(sizeof(FastCell));
        if(p)readFaces(p,150);
    }
    fclose(fp);
    if(!ok){close();return false;}
    x=(h.i-31.5f)*.5f;y=(h.j-31.5f)*.5f;
    yaw=h.angle*.017453293f;motion=0;phase=0;id=which;body={};
    return true;
}
static bool clear(float u,float v){
    if(lobby){
        if(u>=11.5f&&fabsf(v-5.5f)>.94f)return false;
        if(u>=8&&fabsf(v-5.5f)<.85f)return true;
    }
    int i=int(u*2+32),j=int(v*2+32);
    return unsigned(i)<64&&unsigned(j)<64&&block->walk[j*64+i];
}
static bool preloadLobby(){
    if(loadedBytes==previewSize)return true;
    auto fp=openData("rooms.bin");
    if(!fp){if(lobby)releaseLobby();return false;}
    if(!lobby){
        uint32 h[2];
        if(!bulkRead(fp,h,8,0)||memcmp(h,"VCR2",4)||uint16(h[1])!=2074){fclose(fp);return false;}
        lobby=true;centerTag=0;loadedBytes=0;
        block=new(static_cast<void*>(skyline)) Block;
    }
    int budget=4096;
    auto part=[&](void* ptr,int n,int start){
        int pos=loadedBytes-start;
        if(pos<0||pos>=n||!budget)return true;
        int size=min(n-pos,budget);
        if(!bulkRead(fp,static_cast<uint8_t*>(ptr)+pos,size,512+loadedBytes))return false;
        loadedBytes+=size;budget-=size;return true;
    };
    bool ok=part(block->walk,4096,0)&&part(centerTiles,6080,4096)&&part(block->tiles,4608,10176)&&
            part(block->mesh,448*32,baseSize)&&part(centerFaces,276*32,baseSize+448*32);
    fclose(fp);
    if(!ok){releaseLobby();return false;}
    if(loadedBytes<previewSize)return false;
    count=724;return true;
}
static void geometryAt(const Transform& t){
    int remaining=count;
    auto facesAt=[&](const void* src,int n){
        for(int i=0;i<n&&remaining;i++,remaining--){
            const auto& f=static_cast<const PackedFace*>(src)[i];
            auto tile=f.tile<38?centerTiles->tiles[f.tile]:f.tile<110?block->tiles[f.tile-38]:nullptr;
            drawFace(f,t,tile,-1,f.tile<38?16:8);
        }
    };
    facesAt(block->mesh,448);facesAt(centerFaces,276);
    for(auto p:cacheCells)if(p&&remaining)facesAt(p,150);
}
static void drawLobby(float s,float c,float back,float height){
    if(loadedBytes!=previewSize)return;
    if(id<0){
        float u=threshold-px,v=-1277.5f-py;
        float z=back+s*u+c*v;
        if(z<cameraClip-2||fabsf(c*u-s*v)>.78f*z+5)return;
    }
    float dx=219-px,dy=-1283-py;
    geometryAt({c*dx-s*dy,11-height,back+s*dx+c*dy,c,s});
}
static void draw(float s,float c){
    fill_n(&worldPixels[0][0],14400,uint16(0xc520));
    cameraClip=3.58f;scenery=true;
    geometryAt({s*y-c*x,-1.95f,4.35f-s*x-c*y,c,s});
    scenery=false;
    for(auto& d:zBuffer)d&=0x7fff;
}
}
