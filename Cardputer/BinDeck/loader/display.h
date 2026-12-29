#pragma once
// Render one scanline at a time: the application may already occupy low SRAM.
enum {LCD_RST=33, DC=34, DATA=35, SCK=36, SELECT=37, LIGHT=38};
static void lcdByte(uint8_t v){
    for(int i=0;i<8;i++){
        if(v&128) high(DATA);else low(DATA);
        high(SCK);v<<=1;low(SCK);
    }
}
static void command(uint8_t v){
    low(DC);lcdByte(v);high(DC);
}
static void lcdInit(void){
    pin(LIGHT,true,false,false);pin(SELECT,true,true,false);
    pin(DC,true,false,false);pin(DATA,true,false,false);pin(SCK,true,false,false);
    pin(LCD_RST,true,false,false);ets_delay_us(30000);high(LCD_RST);
    ets_delay_us(130000);low(SELECT);
    command(0x11);ets_delay_us(130000);command(0x3a);lcdByte(0x55);
    command(0x36);lcdByte(0x60);command(0x21);
    command(0x2a);lcdByte(0);lcdByte(40);lcdByte(1);lcdByte(23);
    command(0x2b);lcdByte(0);lcdByte(53);lcdByte(0);lcdByte(187);
    command(0x13);command(0x29);ets_delay_us(20000);high(SELECT);
}
enum {BG=0x0863, BAR=0x10c6, DEEP=0x1149, MINT=0x46d8, BLUE=0x2b16, SKY=0x963f,
      SNOW=0xf7df, MUTED=0x8cf5, GOLD=0xfeab, LIME=0xc7e9, PINK=0xfc37};
static uint16_t row[240];
static int scan;
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./:_?+!";
static const uint8_t letters[][5]={
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},
    {98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
    {62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},{38,73,73,73,62},
    {8,8,8,8,8},{0,0,96,0,0},{64,32,16,8,4},{0,0,54,0,0},{64,64,64,64,64},
    {2,1,81,9,6},{8,8,62,8,8},{0,0,95,0,0}
};
static void rect(int x,int y,int w,int h,uint16_t color){
    if(scan<y||scan>=y+h)return;
    for(int i=x;i<x+w&&i<240;++i)if(i>=0)row[i]=color;
}
static void text(int x,int y,const char* s,uint16_t color,int scale,int limit){
    if(scan<y||scan>=y+7*scale)return;
    int bit=(scan-y)/scale;
    for(int k=0;*s&&k<limit;++s,++k,x+=6*scale){
        char c=*s;
        if(c>='a'&&c<='z')c-=32;
        if(c==' ')continue;
        const char* p=strchr(alphabet,c);
        int id=p?(int)(p-alphabet):41;
        for(int i=0;i<5;i++)if(letters[id][i]&(1<<bit))
            rect(x+i*scale,scan,scale,1,color);
    }
}
static void label(int x,int y,const char* s,uint16_t color){text(x,y,s,color,1,38);}
static char* decimal(char* dst,uint32_t n){
    char tmp[11];int i=0;
    do {tmp[i++]='0'+n%10;n/=10;}while(n);
    while(i)*dst++=tmp[--i];
    *dst=0;return dst;
}
static void headerBar(const char* title,const char* hint){
    rect(0,0,240,135,BG);
    rect(0,0,240,25,BAR);rect(0,25,240,1,DEEP);
    rect(8,5,14,15,MINT);rect(8,5,3,2,BAR);rect(10,12,10,6,BAR);
    for(int j=13;j<=19;j+=3)rect(j,6,2,4,BAR);
    text(29,6,title,SNOW,2,12);
    label(231-6*strlen(hint),9,hint,MINT);
    rect(0,118,240,17,BAR);rect(0,117,240,1,DEEP);
}
static void paint(void);
static void draw(bool capture){
    if(capture)usb("BD RGB565");
    else {low(SELECT);command(0x2c);}
    for(scan=0;scan<135;++scan){
        paint();
        feed();
        if(capture){
            for(int i=0;i<480;i+=60){
                int lim=3000;
                while(!(USB(4)&2)&&--lim)ets_delay_us(10);
                if(!lim)return;
                for(int j=0;j<60;j++)USB(0)=((uint8_t*)row)[i+j];
                USB(4)=1;
            }
        }else for(int i=0;i<240;++i){lcdByte(row[i]>>8);lcdByte(row[i]);}
    }
    if(!capture){high(SELECT);high(LIGHT);}
}
