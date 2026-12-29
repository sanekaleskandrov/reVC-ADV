// VCB2: shared vertices, 10-bit indices and spatial groups of <=12 faces.
// The core mesh uses the same storage as an ordinary FastCell. If optional
// blocks are missing, fall back to the original city stream.
namespace Blocks {
struct Base{uint16 words[2048];uint8_t tile[24][64];};
struct Extension{uint16 words[4352];uint8_t tile[16][64];};
static_assert(sizeof(Base)==sizeof(FastCell)-12&&sizeof(Extension)<=sizeof(ExtraCell)-12);
static_assert(sizeof(CenterFaces)>=8704);
static bool enabled=true;
// scratch is otherwise idle until the detail layer. Project a vertex at
// most once per block, leaving near-plane crossings to the general clipper.
constexpr int vertexLimit=680;
struct Projections{RV v[vertexLimit];uint8_t flags[vertexLimit];};
static_assert(sizeof(Projections)<=sizeof scratch.tiles);
static bool valid(const uint16* a,int capacity){
    unsigned n=a[0],faces=a[1],offset=2+5*n;
    if(n>vertexLimit||faces>1152||offset>unsigned(capacity))return false;
    while(faces){
        if(offset+4>unsigned(capacity))return false;
        unsigned m=a[offset+3];offset+=4;
        if(!m||m>12||m>faces||offset+m*3>unsigned(capacity))return false;
        for(unsigned j=0;j<m*3;j++)if((a[offset++]&1023)>=n)return false;
        faces-=m;
    }
    return true;
}
RASTER static void draw(const uint16* a,const Base& core,const Extension* extra,bool center,const Transform& t){
    auto verts=reinterpret_cast<const PackedVertex*>(a+2);
    auto& proj=*reinterpret_cast<Projections*>(scratch.tiles);
    memset(proj.flags,0,a[0]);
    auto prepare=[&](int i) __attribute__((always_inline)) {
        unsigned bits=proj.flags[i];
        if(!bits){
            auto p=verts[i];
            float x=p.x/64.f,y=p.y/64.f;
            RV v={t.x+t.c*x-t.s*y,t.y+p.z/64.f,t.z+t.s*x+t.c*y,p.u/64.f,p.v/64.f};
            bits=32|(v.z<cameraClip)|((v.x<-.78f*v.z)<<1)|((v.x>.78f*v.z)<<2)|
                 ((v.y<-.55f*v.z)<<3)|((v.y>.34f*v.z)<<4);
            proj.flags[i]=bits;
            if(!(bits&1))proj.v[i]=project(v);
        }
        return bits;
    };
    auto p=a+2+5*a[0];
    int total=a[1];
    while(total){
        float u=int16(p[0]),v=int16(p[1]),r=p[2];
        float x=t.x+t.c*u-t.s*v,z=t.z+t.s*u+t.c*v;
        int n=p[3];total-=n;p+=4;
        if(z+r<cameraClip||fabsf(x)>.78f*z+1.28f*r){p+=n*3;continue;}
        for(int k=0;k<n;k++,p+=3){
            unsigned i=p[0],j=p[1],l=p[2];
            unsigned id=(i>>10)|((j>>4)&192);
            uint8_t light=(j>>12)|((l>>6)&240);
            i&=1023;j&=1023;l&=1023;
            unsigned b1=prepare(i),b2=prepare(j),b3=prepare(l);
            if(b1&b2&b3&31)continue;
            bool rich=center&&id<38;
            auto tile=rich?centerTiles->tiles[id]:id<24?core.tile[id]:extra&&id<40?extra->tile[id-24]:nullptr;
            if(((b1|b2|b3)&1)||noBed){
                PackedFace f{uint8_t(id),light,{verts[i],verts[j],verts[l]}};
                drawFace(f,t,tile,-1,rich?16:8);
            }else surfaceTri(proj.v[i],proj.v[j],proj.v[l],tile,light,-1,rich?16:8);
        }
    }
}
static bool render(FastCell& p,bool center,ExtraCell* extra,uint32 pos,int cell,const Transform& t){
    if(!enabled)return false;
    const uint32 tag=pos|0x80000000u;
    auto core=reinterpret_cast<Base*>(p.faces);
    auto ext=extra?reinterpret_cast<Extension*>(&extra->mesh):nullptr;
    auto local=reinterpret_cast<uint16*>(centerFaces);
    if(p.tag==pos)return false;
    if(p.tag!=tag||(center&&centerTag!=tag)||(extra&&extra->tag!=tag)){
        auto f=openData("blocks.bin");
        if(!f){enabled=false;return false;}
        uint32 h,off=0;
        bool ok=bulkRead(f,&h,4,0)&&!memcmp(&h,"VCB2",4)&&bulkRead(f,&off,4,4+4*cell);
        if(!off||off<16896||off>64000000){fclose(f);if(!ok)enabled=false;return false;}
        if(p.tag!=tag){
            p.tag=0;
            ok=ok&&bulkRead(f,core,sizeof(Base),off)&&valid(core->words,2048);
            if(ok)p.tag=tag;
        }
        if(ok&&center&&centerTag!=tag){
            centerTag=0;
            ok=bulkRead(f,local,8704,off+5632)&&valid(local,4352)&&
               bulkRead(f,centerTiles,sizeof(CenterTiles),off+15360);
            if(ok)centerTag=tag;
        }
        if(ok&&extra&&extra->tag!=tag){
            extra->tag=0;
            ok=bulkRead(f,ext,sizeof(Extension),off+5632)&&valid(ext->words,4352);
            if(ok)extra->tag=tag;
        }
        fclose(f);
        if(!ok){enabled=false;return false;}
    }
    draw(core->words,*core,ext,center,t);
    if(center||extra)draw(center?local:ext->words,*core,ext,center,t);
    return true;
}
}
