// Offline CPU rasterizer: 8 views of one skinned pose. The two scale bytes,
// 15 RGB565 colours, 48 row spans and 4-bit texels share one FAT sector.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
using namespace std;
struct P{float x,y,z;};
extern "C" __declspec(dllexport) int bake(const int16_t* xyz,int n,const float* uv,
        const uint16_t* faces,int nf,const uint8_t* tex,const uint8_t* pal,uint8_t* out){
    if(n<=0||n>2500)return -1;
    P points[2500];
    for(int view=0;view<8;view++,out+=512){
        float s=sinf(view*.7853981634f),c=cosf(view*.7853981634f),wide=.1f,high=.1f;
        for(int i=0;i<n;i++){
            float x=xyz[3*i]/4096.f,y=xyz[3*i+1]/4096.f,z=xyz[3*i+2]/4096.f;
            wide=max(wide,fabsf(x*c+y*s));high=max(high,z);
        }
        int sy=min(26,int(45/high)),sx=min(26,int(15/wide));
        if(sy<12)return -2;
        for(;;sx--){
            if(sx<6)return -3;
            for(int i=0;i<n;i++){
                float x=xyz[3*i]/4096.f,y=xyz[3*i+1]/4096.f,z=xyz[3*i+2]/4096.f;
                points[i]={16+sx*(x*c+y*s),46-sy*z,x*s-y*c};
            }
            uint8_t pic[1536]={};float depth[1536];fill_n(depth,1536,-10.f);
            for(int k=0;k<nf;k++){
                int a=faces[4*k+1],b=faces[4*k],d=faces[4*k+3];
                if(max({a,b,d})>=n)return -4;
                auto A=points[a],B=points[b],D=points[d];
                float det=(B.x-A.x)*(D.y-A.y)-(B.y-A.y)*(D.x-A.x);
                if(fabsf(det)<.001f)continue;
                float inv=1/det;
                int right=min(31,int(max({A.x,B.x,D.x}))),bottom=min(47,int(max({A.y,B.y,D.y})));
                for(int y=max(0,int(min({A.y,B.y,D.y})));y<=bottom;y++)
                for(int x=max(0,int(min({A.x,B.x,D.x})));x<=right;x++){
                    float u=((x-A.x)*(D.y-A.y)-(y-A.y)*(D.x-A.x))*inv;
                    float v=((y-A.y)*(B.x-A.x)-(x-A.x)*(B.y-A.y))*inv,w=1-u-v;
                    if(min({u,v,w})<-.001f)continue;
                    float z=A.z*w+B.z*u+D.z*v;int pos=y*32+x;
                    if(z<depth[pos])continue;
                    depth[pos]=z;
                    auto sample=[&](int axis){return int(128*(uv[2*a+axis]*w+uv[2*b+axis]*u+uv[2*d+axis]*v))&127;};
                    pic[pos]=1+tex[sample(0)+128*sample(1)];
                }
            }
            memset(out,0,512);out[0]=sx;out[1]=sy;memcpy(out+2,pal,30);
            int used=0;
            for(int y=0;y<48;y++){
                auto row=pic+32*y;
                int a=0,b=32;while(a<b&&!row[a])a++;
                while(b>a&&!row[b-1])b--;
                out[32+2*y]=a;out[33+2*y]=b-a;
                for(int x=a;x<b;x++,used++)if(used<768)out[128+used/2]|=row[x]<<((used&1)*4);
            }
            if(used<45)return -5;
            if(used<=768)break;
        }
    }
    return 0;
}
