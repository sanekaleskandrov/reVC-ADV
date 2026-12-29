// Project the sea after the terrain so its depth can also tell us where
// the beach meets the surface. The two wave trains move in world space.
RASTER static void drawSea(float s,float c,float back,float height){
    if(waterLayers==5||height<=6)return;
    constexpr int8_t swell[]={0,3,6,9,11,13,15,16,16,16,15,13,11,9,6,3,
                              0,-3,-6,-9,-11,-13,-15,-16,-16,-16,-15,-13,-11,-9,-6,-3};
    constexpr uint16 ocean[]={0x0351,0x0393,0x03f4,0x0455,0x04b6,0x2578,0x5e3b,0xb75e};
    float f=105.f*max(zoom,1);
    int clock=int(signalClock*16);
    bool wake=driver>=0&&foot<=6.1f&&speed>1.f&&(rideKind(actors[driver].model)==2||seaways);
    for(int y=35;y<90;y++){
        float z=f*(height-6)/(y-34);
        if((waterLayers==1&&z>65)||(waterLayers==2&&z<=65))continue;
        int depth=max(1,int(12000/z));
        float step=z/f,along=z-back;
        float a=px+along*s,b=py+along*c;
        int width=z>45?4:2;
        auto d=zBuffer+y*160;
        for(int x=0;x<160;x+=width){
            if(d[x]>=depth&&d[x+1]>=depth&&(width==2||(d[x+2]>=depth&&d[x+3]>=depth)))continue;
            float cross=(x+width/2-80)*step;
            float u=a+cross*c,v=b-cross*s;
            if(!sea(u,v))continue;
            int p=int(u*9+v*5),q=int(v*17-u*3);
            int wave=swell[(p+clock)&31]+swell[(q-clock)&31]+swell[((p+q)*2+clock*2)&31]/2;
            int tone=clamp((wave+34)>>4,0,4);
            if(wave>30)tone=5+(wave>36);
            bool foam=wake&&along<0&&fabsf(fabsf(cross)-(1.2f-along*.32f))<.42f+.008f*wave;
            if(foam)tone=wave>0?7:6;
            for(int i=x;i<x+width;i++){
                if(d[i]>=depth)continue;
                int shade=tone;
                if(d[i]&&d[i]*8>depth*7)shade=max(shade,wave>6?7:5);
                uint16 col=ocean[waterLayers==3?2:waterLayers==4?5:shade];
                worldPixels[y][i]=uint16(col>>8|col<<8);
                d[i]=depth;
            }
        }
    }
}
