// World coordinates match the IPL files. Fetch the 3x3 directory on cell changes.
static int currentCell=-1,cellLoads=0;
static uint32 offsets[3][4];
static uint8_t heights[4096],mapPixels[4096];
static FILE* peopleFile;
#include "water.inc"
#include "marine.inc"
static bool underBridge(float x,float y){
    for(auto& b:bridges)if(x>=b[0]&&x<b[2]&&y>=b[1]&&y<b[3])return true;
    return false;
}
static bool sea(float x,float y){
    // WATERPRO's 128 x 128 grid ends inside the playable eastern ocean.
    if(x>=1648||x< -2448||y>=2048||y< -2048)return true;
    int i=int(x+2448)/32,j=int(y+2048)/32;
    return unsigned(i)<128&&unsigned(j)<128&&(waterBits[i*16+j/8]&(1<<(j&7)));
}
constexpr int noFloor=-32768;
static bool seekWorld(uint32 pos,void* dest,size_t n){
    if(!bulkRead(worldFile,dest,n,pos)){
        ready=false;error="City SD read";return false;
    }
    return true;
}
static int cellFor(float x,float y){
    int i=int(floorf((x+2048)/64)),j=int(floorf((y+2048)/64));
    if(i<1||j<1||i>62||j>62)return -1;
    return i+64*j;
}
static bool loadCell(int id){
    if(id<0)return false;
    if(currentCell==id)return true;
    for(int row=0;row<3;row++)
        if(!seekWorld(4+4*(id-1+64*(row-1)),offsets[row],16))return false;
    uint32 start=offsets[1][1];
    if(offsets[1][2]==start){
        memset(heights,0,sizeof heights);memset(mapPixels,155,sizeof mapPixels);
        currentCell=id;cellLoads++;return true;
    }
    if(offsets[1][2]<=start+8195){currentCell=-1;return false;}
    if(!seekWorld(start+4,heights,sizeof heights)||!seekWorld(start+4100,mapPixels,sizeof mapPixels))return false;
    currentCell=id;cellLoads++;return true;
}
static int elevation(float x,float y){
    int cell=cellFor(x,y);
    if(cell<0)return noFloor;
    int idx=(int(floorf(x))&63)+64*(int(floorf(y))&63);
    uint8_t h=0;
    if(cell==currentCell)h=heights[idx];
    else{
        if(currentCell<0)return noFloor;
        int i=cell%64-currentCell%64+1,j=cell/64-currentCell/64+1;
        if(unsigned(i)>2||unsigned(j)>2||offsets[j][i+1]<=offsets[j][i]+8195)return noFloor;
        if(!seekWorld(offsets[j][i]+4+idx,&h,1))return noFloor;
    }
    if(!h)return noFloor;
    // Some generated routes cross the submerged beach. Keep the camera
    // above the waves while preserving holes and the original bridge deck.
    if(h<53&&sea(x,y))h=53;
    return (int(h)-32)*8;
}
static uint16 unpack332(unsigned index){
    unsigned r=(index>>5)*31/7,g=(index>>2&7)*9,b=(index&3)*31/3;
    return (r<<11)|(g<<5)|b;
}
