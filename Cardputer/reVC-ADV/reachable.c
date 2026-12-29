// Offline grid search. A passable step must match moveTo()'s 0.51 m limit.
#include <stdint.h>
#include <stdlib.h>
#define N 4096
static uint8_t h[N*N],prev[N*N],connected[N*N];
static int q[N*N],step[]={1,-1,N,-N};
static int search(int start,int end){
    int lo=0,hi=0;
    q[hi++]=start;prev[start]=5;
    while(lo<hi){
        int i=q[lo++];
        if(i==end)break;
        for(int j=0;j<4;j++){
            int k=i+step[j];
            if(!prev[k]&&h[k]&&abs(h[i]-h[k])<=2){prev[k]=j+1;q[hi++]=k;}
        }
    }
    return hi;
}
__declspec(dllexport) int startGrid(const uint8_t* src,int start){
    for(int y=64;y<N-64;y++)for(int x=64;x<N-64;x++)h[y*N+x]=src[y*N+x];
    int n=search(start,-1);
    for(int j=0;j<n;j++){connected[q[j]]=1;prev[q[j]]=0;}
    return n;
}
__declspec(dllexport) int snap(int p){
    int best=256*256,id=-1;
    for(int y=-255;y<=255;y++)for(int x=-255;x<=255;x++){
        int d=x*x+y*y,k=p+y*N+x;
        if(d<best&&k>=0&&k<N*N&&connected[k]){best=d;id=k;}
    }
    return id;
}
__declspec(dllexport) int pathTo(int a,int b,int* path){
    int n=search(a,b),len=0;
    if(prev[b])while(len<16384){
        path[len++]=b;if(b==a)break;b-=step[prev[b]-1];
    }
    for(int i=0;i<n;i++)prev[q[i]]=0;
    return len;
}
