// Coordinates in eighths of a metre. High bit of the link offset is the IPL disabled flag.
struct PathNode{int16 x,y,z;uint16 first;};
#include "graph.inc"
static_assert(sizeof(PathNode)==8);
static FILE* graphFile;
constexpr int edgeBase=nodeCount*8;
constexpr int graphBytes=(edgeBase+edgeCount*2+511)&~511;
struct GraphPage{int tag;uint8_t bytes[512];};
static GraphPage graphCache[8];
// INITIAL walks the complete node table 47 times. Release this temporary
// copy before the first frame; the regular page cache stays active afterwards.
static PathNode* bootNodes[5];
static void releaseNodes(){
    for(int i=0;i<5;i++){
        if(i==2||i==3)free(bootNodes[i]);
        bootNodes[i]=nullptr;
    }
}
template<class T,int count,int base> struct Table {
    T operator[](int i)const{
        if(unsigned(i)>=count||error){fail("Graph index");return {};}
        if constexpr(base==0)if(bootNodes[i/2048])return bootNodes[i/2048][i%2048];
        int at=base+i*sizeof(T),block=at>>9;
        auto& page=graphCache[block%8];
        if(page.tag!=block+1){
            if(!bulkRead(graphFile,page.bytes,512,block*512)){
                fail("Graph SD read");return {};
            }
            page.tag=block+1;
        }
        T item;memcpy(&item,page.bytes+(at&511),sizeof item);return item;
    }
};
static Table<PathNode,nodeCount,0> nodes;
static Table<uint16,edgeCount,edgeBase> links;
static uint8_t disabled[(nodeCount+7)/8];
static int roadOps[2],roadChanges[2];
static bool closed(int i){return disabled[i/8]&(1u<<(i%8));}
static void setClosed(int i,bool value){
    if(value)disabled[i/8]|=1u<<(i%8);
    else disabled[i/8]&=~(1u<<(i%8));
}
static int firstEdge(int i){return i==nodeCount?edgeCount:nodes[i].first&32767;}
static bool startGraph(){
    graphFile=openData("graph.bin");
    if(!graphFile||fseek(graphFile,0,SEEK_END)||ftell(graphFile)!=graphBytes)return false;
    // At boot the rasterizer is idle. Leave only two 16 KiB heap allocations.
    static_assert(sizeof scratch>=16384&&sizeof zBuffer>=16384+(nodeCount-8192)*8);
    bootNodes[0]=reinterpret_cast<PathNode*>(scratch.tiles);
    bootNodes[1]=reinterpret_cast<PathNode*>(zBuffer);
    bootNodes[4]=reinterpret_cast<PathNode*>(zBuffer+8192);
    for(int i=0;i<5;i++){
        size_t bytes=min(2048,nodeCount-2048*i)*sizeof(PathNode);
        if(i==2||i==3){
#ifdef ESP_PLATFORM
            if(heap_caps_get_free_size(MALLOC_CAP_8BIT)<bytes+12000)continue;
#endif
            bootNodes[i]=(PathNode*)malloc(bytes);
            if(!bootNodes[i])continue;
        }
        if(!bulkRead(graphFile,bootNodes[i],bytes,i*2048*sizeof(PathNode))){releaseNodes();return false;}
    }
    int last=0;
    for(int i=0;i<nodeCount;i++){
        auto p=nodes[i];int first=p.first&32767;
        if(error||first<last||first>edgeCount||first-last>32)return false;
        last=first;setClosed(i,p.first&32768);
    }
    for(int i=0;i<edgeCount;i++)if(links[i]>=nodeCount||error)return false;
    return true;
}
static int degree(int i){return firstEdge(i+1)-firstEdge(i);}
// As in CPathFind::SwitchOffNodeAndNeighbours, propagate to the next junction.
// Walk each side separately without recursion on the ESP main task stack.
static void changeChain(int i,bool value){
    setClosed(i,value);roadChanges[i>=carNodes]++;
    if(degree(i)>=3)return;
    for(int e=firstEdge(i);e<firstEdge(i+1);e++){
        int next=links[e],prev=i;
        while(closed(next)!=value&&degree(next)<3){
            setClosed(next,value);roadChanges[next>=carNodes]++;
            if(degree(next)<2)break;
            int j=firstEdge(next);
            int ahead=links[j]==prev?links[j+1]:links[j];
            prev=next;next=ahead;
        }
    }
}
static void switchArea(bool ped,bool off){
    float r[6];memcpy(r,ScriptParams,sizeof r);
    for(int i=0;i<3;i++)if(r[i]>r[i+3])swap(r[i],r[i+3]);
    roadOps[ped]++;
    for(int i=ped?carNodes:0;i<(ped?nodeCount:carNodes);i++){
        auto p=nodes[i];
        if(p.x>=r[0]*8&&p.x<=r[3]*8&&p.y>=r[1]*8&&p.y<=r[4]*8&&p.z>=r[2]*8&&p.z<=r[5]*8&&closed(i)!=off)
            changeChain(i,off);
    }
}
