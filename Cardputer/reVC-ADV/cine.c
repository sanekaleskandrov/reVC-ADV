// Offline CPU renderer for the supplied skinned cutscene models.
#include <math.h>
#include <stdint.h>
typedef struct {float x,y,z,u,v;} V;
static V project(V a){
    float z=1/a.z;
    return (V){128+a.x*z,64-a.y*z,z,a.u*z,a.v*z};
}
static void triangle(V a,V b,V c,const uint8_t* tex,uint8_t* pixels,float* depth){
    float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
    if(fabsf(det)<.01f)return;
    int l=fmaxf(0,fminf(a.x,fminf(b.x,c.x))),r=fminf(255,fmaxf(a.x,fmaxf(b.x,c.x)));
    int t=fmaxf(0,fminf(a.y,fminf(b.y,c.y))),d=fminf(127,fmaxf(a.y,fmaxf(b.y,c.y)));
    for(int y=t;y<=d;y++)for(int x=l;x<=r;x++){
        float u=((x+.5f-a.x)*(c.y-a.y)-(y+.5f-a.y)*(c.x-a.x))/det;
        float v=((y+.5f-a.y)*(b.x-a.x)-(x+.5f-a.x)*(b.y-a.y))/det,w=1-u-v;
        if(u<0||v<0||w<0)continue;
        float z=a.z*w+b.z*u+c.z*v;
        int pos=y*256+x;
        if(z<=depth[pos])continue;
        int tx=(int)floorf(128*(a.u*w+b.u*u+c.u*v)/z)&127;
        int ty=(int)floorf(128*(a.v*w+b.v*u+c.v*v)/z)&127;
        const uint8_t* p=tex+4*(ty*128+tx);
        if(p[3]<100)continue;
        depth[pos]=z;
        for(int k=0;k<3;k++)pixels[3*pos+k]=p[k];
    }
}
__declspec(dllexport) void draw(const float* xyz,const float* uv,const uint16_t* faces,int n,
    const uint8_t* tex,uint8_t* pixels,float* depth){
    for(int i=0;i<n;i++,faces+=4){
        V v[3],out[4];int count=0,reject=31;
        for(int j=0;j<3;j++){
            int k=faces[j];const float* p=xyz+3*k;
            v[j]=(V){p[0],p[1],p[2],uv[k*2],uv[k*2+1]};
            reject&=(p[2]<.045f)|((p[0]<-128*p[2])<<1)|((p[0]>128*p[2])<<2)|
                    ((p[1]<-64*p[2])<<3)|((p[1]>64*p[2])<<4);
        }
        if(reject)continue;
        for(int j=0;j<3;j++){
            V a=v[j],b=v[(j+1)%3];
            if(a.z>=.045f)out[count++]=project(a);
            if((a.z>=.045f)!=(b.z>=.045f)){
                float t=(.045f-a.z)/(b.z-a.z);
                out[count++]=project((V){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),.045f,a.u+t*(b.u-a.u),a.v+t*(b.v-a.v)});
            }
        }
        for(int j=2;j<count;j++)triangle(out[0],out[j-1],out[j],tex+65536*faces[3],pixels,depth);
    }
}
