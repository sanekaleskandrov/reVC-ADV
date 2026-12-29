// The depth and tile buffers are free between the last rendered pixel and
// the LCD transfer. Only the next few bends survive into the next frame.
namespace GPS {
struct Point{int16 x,y;};
struct Road{Point p;uint16 links[4];};
struct Search{uint16 distance,next,queue;bool queued;};
static_assert(sizeof(Road)*1800<=sizeof zBuffer&&sizeof(Search)*1800<=sizeof scratch);
static Point path[24];
static int count;
static float startX,startY,endX,endY;
static void route(const Target& goal){
    startX=px;startY=py;endX=goal.x;endY=goal.y;count=0;
    auto roads=reinterpret_cast<Road*>(zBuffer);
    auto work=reinterpret_cast<Search*>(&scratch);
    if(!packRead(roads,roadCount*sizeof(Road),66048))return;
    float da=150*150,db=da;
    int a=-1,b=-1;
    for(int i=0;i<roadCount;i++){
        auto p=roads[i].p;
        float u=sq(p.x-px)+sq(p.y-py),v=sq(p.x-endX)+sq(p.y-endY);
        if(u<da){da=u;a=i;}
        if(v<db){db=v;b=i;}
        work[i]={65535,65535,0,false};
    }
    if(a<0||b<0||a==b)return;
    int head=0,tail=1;
    work[0].queue=b;work[b].distance=0;
    while(head<tail){
        int i=work[head++%roadCount].queue;
        work[i].queued=false;
        auto p=roads[i].p;
        for(int j:roads[i].links){
            if(j>=roadCount)break;
            auto q=roads[j].p;
            int d=work[i].distance+max(1,int(sqrtf(sq(p.x-q.x)+sq(p.y-q.y))+.5f));
            if(d>=work[j].distance)continue;
            work[j].distance=d;work[j].next=i;
            if(!work[j].queued){work[tail++%roadCount].queue=j;work[j].queued=true;}
        }
    }
    if(work[a].distance==65535)return;
    for(;a<roadCount&&count<24;a=work[a].next)path[count++]=roads[a].p;
}
static void draw(const Target& goal,float distance){
    if(distance<3)return;
    bool ground=driver<0||rideKind(actors[driver].model)<2;
    bool road=ground&&distance>42&&(driver>=0||Work::job);
    bool walk=ground&&driver<0&&!Work::job&&distance>12;
    // Moving targets advance every tick; keep the road path between nearby
    // samples and draw the final segment to the live position below.
    if(road&&(sq(endX-goal.x)+sq(endY-goal.y)>8*8||sq(px-startX)+sq(py-startY)>26*26))route(goal);
    int n=road&&count?count:walk?(stage<Passed?routeStart[stage+1]-routeStart[stage]:Chapters::r.count):0;
    // Collect only points ahead. Project onto the closest segment so the
    // route does not double back to a node the player has already passed.
    Point ahead[18];
    int used=0;float best=1e10f,x=px,y=py;
    RouteCursor cursor;
    for(int i=0;i<n;i++){
        Point p;
        if(road&&count)p=path[i];
        else if(stage<Passed){
            cursor.move(routeStart[stage]+i);p={int16(cursor.x),int16(cursor.y)};
        }else p={Chapters::r.dots[i][0],Chapters::r.dots[i][1]};
        float dx=p.x-x,dy=p.y-y;
        float k=i?clamp(((px-x)*dx+(py-y)*dy)/max(1.f,dx*dx+dy*dy),0.f,1.f):1;
        float u=x+k*dx,v=y+k*dy,d=sq(u-px)+sq(v-py);
        if(d<=best){
            best=d;used=0;
            ahead[used++]={int16(roundf(u)),int16(roundf(v))};
        }
        if(used<17)ahead[used++]=p;
        x=p.x;y=p.y;
    }
    if(best>distance*distance)used=0;
    ahead[used++]={int16(roundf(goal.x)),int16(roundf(goal.y))};
    // Dark outline and pink centre, clipped to the circular radar.
    for(int pass=0;pass<2;pass++){
        x=y=0;
        for(int i=0;i<used;i++){
            float dx=(ahead[i].x-px)*.25f-x,dy=(py-ahead[i].y)*.25f-y;
            int steps=max(1,int(ceilf(max(fabsf(dx),fabsf(dy)))));
            dx/=steps;dy/=steps;
            for(int j=0;j<steps;j++){
                x+=dx;y+=dy;
                float r=x*x+y*y;
                if(r>14*14)break;
                if(r>5)dot(21+roundf(x),114+roundf(y),1-pass,pass?rgb(255,66,164):0);
            }
            if(x*x+y*y>14*14)break;
        }
    }
}
}
