#include "ink.h"

const Ink dye[7]={BLUE,PINK,GOLD,RGB(255,129,35),MINT,RGB(183,126,255),IVORY};
static Ink *fb;
static int pitch;
static Ink art[480*480],washed[480*480],face[240*320],cast[95424];
static struct {Ink pal[3][64];uint8_t pix[480*480];} source;
static int cached=-1,portrait=-1,staged=-1;
static bool ioError;
typedef struct {uint32_t cp;uint16_t index;uint8_t step,pad;} Glyph;
static uint32_t font[8192];
static uint8_t *bitmap;
static int glyphs;

bool init_graphics(void){
    const char *file="/assets/res/font.bin";
    if(!read_file(file,0,font,32)||font[0]!=0x46574e43||font[3]>1000||font[6]!=24)return false;
    glyphs=font[3];
    bitmap=(uint8_t *)font+32+glyphs*8;
    return read_file(file,32,font+8,glyphs*32)&&read_file("/assets/res/cast.bin",0,cast,sizeof cast);
}

static int fetch(int k){
    int off=384*k+230400*min(k,9)+153600*clamp(k-9,0,12)+76800*max(k-21,0);
    int len=k<9?230400:k<21?153600:76800;
    if(!read_file("/assets/res/city.bin",off,&source,len+384)){
        ioError=true;staged=-1;return 0;
    }
    staged=k;
    return len;
}
void backdrop(int k){
    if(cached==k)return;
    int len=fetch(k);
    if(!len)return;
    cached=k;
    for(int i=0;i<len;i++)art[i]=source.pal[0][source.pix[i]];
}

static void brush(Point,Point);
void reset_canvas(void){
    if(staged!=R.d+2&&!fetch(R.d+2))return;
    // Each cleared block restores another strip of the district from the left.
    for(int y=0;y<480;y++){
        int edge=R.room?R.room*85+(480-y)/9+(y*17)%13-33:0;
        for(int x=0;x<480;x++){
            int i=y*480+x;
            washed[i]=source.pal[x<edge?2:1][source.pix[i]];
        }
    }
    for(int i=0;i<R.marks&&i<72;i++){
        Point a={R.strokes[i].x,R.strokes[i].y},b={R.strokes[i].u,R.strokes[i].v};
        brush(a,b);
    }
    if(portrait!=R.hero){
        if(!fetch(21+R.hero))return;
        for(int i=0;i<240*320;i++)face[i]=source.pal[0][source.pix[i]];
        portrait=R.hero;
    }
}
void paint(Point a,Point b){
    if(R.marks<72){
        int i=R.marks++;
        R.strokes[i].x=a.x;R.strokes[i].y=a.y;
        R.strokes[i].u=b.x;R.strokes[i].v=b.y;
    }
    brush(a,b);
}
static void brush(Point a,Point b){
    // Span fill the swept capsule, once per link, never scan the whole frame.
    int steps=distance(a,b)/12+1;
    for(int j=0;j<=steps;j++){
        int x=a.x+(b.x-a.x)*j/steps,y=a.y+(b.y-a.y)*j/steps;
        for(int dy=-39;dy<=39;dy++){
            int yy=y+dy;
            if(yy<0||yy>=480)continue;
            int noise=(yy*179+13*j)%17;
            int side=39-sq(dy)/46+noise;
            int l=yy*480+max(0,x-side),h=yy*480+min(480,x+side);
            memcpy(washed+l,art+l,2*(h-l));
        }
    }
}

static void blit(int x,int y,int w,int h,const Ink *p,int stride){
    if(x<0){w+=x;p-=x;x=0;}
    if(y<0){h+=y;p-=y*stride;y=0;}
    w=min(480-x,w);h=min(480-y,h);
    if(w<=0||h<=0)return;
    if(w==pitch&&stride==w){memcpy(fb+y*pitch,p,2*w*h);return;}
    for(int j=0;j<h;j++)memcpy(fb+(j+y)*pitch+x,p+j*stride,w*2);
}
void page(int y){
    if(y<0){
        int h=clamp(-y-1,0,480);
        blit(0,0,480,480-h,washed,480);
        blit(0,480-h,480,h,art+(480-h)*480,480);
    }else blit(0,y,480,cached<9?480:320,art,480);
}
void mug(int k,int x,int y,int top,int h){
    if(portrait!=k){
        if(!fetch(21+k))return;
        for(int i=0;i<240*320;i++)face[i]=source.pal[0][source.pix[i]];
        portrait=k;
    }
    blit(x,y,240,h,face+240*top,240);
}

static inline void span(int x,int y,int w,Ink c){
    if((unsigned)y>=480)return;
    if(x<0){w+=x;x=0;}
    w=min(w,480-x);
    if(w<=0)return;
    Ink *p=fb+y*pitch+x;
    // Let clang use native word stores for adjacent pixel pairs.
    if(((uintptr_t)p&2)&&w){*p++=c;--w;}
    uint32_t cc=c|((uint32_t)c<<16);
    while(w>=2){__builtin_memcpy(p,&cc,4);p+=2;w-=2;}
    if(w)*p=c;
}
void rect(int x,int y,int w,int h,Ink c){
    int end=min(480,y+h);
    for(int j=max(0,y);j<end;j++)span(x,j,w,c);
}
void slash(int x,int y,int w,int h,int sl,Ink c){
    for(int i=0;i<h;i++)span(x+(h-i)*sl/h,y+i,w,c);
}
void dots(int x,int y,int w,int h,Ink c){
    for(int j=0;j<h;j+=5)for(int i=(j/5%2)*3;i<w;i+=6)span(i+x,y+j,2,c);
}
void ball(int x,int y,int r,Ink c){
    int k=r;
    for(int i=0;i<=r;i++){
        while(k*k+i*i>r*r)k--;
        span(x-k,y+i,k*2+1,c);
        if(i)span(x-k,y-i,k*2+1,c);
    }
}
void ring(int x,int y,int r,int width,Ink c){
    int k=r,b=r-width;
    for(int i=0;i<=r;i++){
        while(k*k+i*i>r*r)k--;
        while(b>=0&&b*b+i*i>=sq(r-width))b--;
        for(int j=0;j<(i?2:1);j++){
            int row=y+(j?-i:i);
            if(b<0)span(x-k,row,2*k+1,c);
            else {span(x-k,row,k-b,c);span(x+b+1,row,k-b,c);}
        }
    }
}
void stroke(Point a,Point b,int thick,Ink c){
    int dx=b.x-a.x,dy=b.y-a.y;
    if(mag(dx)>mag(dy)){
        if(dx<0){Point t=a;a=b;b=t;dx=-dx;dy=-dy;}
        int sy=dy<0?-1:1,e=dx/2,y=a.y,start=a.x;
        for(int x=a.x;x<=b.x;x++){
            e-=mag(dy);
            if(e<0||x==b.x){
                rect(start-thick/2,y-thick/2,x-start+thick,thick,c);
                start=x+1;y+=sy;e+=dx;
            }
        }
    }else{
        if(dy<0){Point t=a;a=b;b=t;dy=-dy;dx=-dx;}
        for(int i=0;i<=dy;i++)span(a.x-thick/2+i*dx/max(dy,1),a.y+i,thick,c);
    }
}
void stamp(int k,int x,int y){
    int w=k<6?66:k<10?54:98;
    const Ink *p=cast+(k<6?k*4356:k<10?26136+(k-6)*2916:37800+(k-10)*9604);
    x-=w/2;y-=w/2;
    int lo=max(0,-x),hi=min(w,480-x);
    for(int j=max(0,-y);j<min(w,480-y);j++){
        const Ink *s=p+j*w;
        for(int i=lo;i<hi;i++)if(s[i])fb[(y+j)*pitch+x+i]=s[i];
    }
}

static const Glyph *glyph(const char **s){
    const uint8_t *p=(const uint8_t *)*s;
    uint32_t cp=*p++;
    if(cp>=192){
        int n=cp<224?1:cp<240?2:3;
        cp&=63>>n;
        while(n--&&*p)cp=(cp<<6)|(*p++&63);
    }
    *s=(const char *)p;
    const Glyph *tab=(const Glyph *)(font+8);
    int l=0,r=glyphs;
    while(l<r){int m=(l+r)>>1;if(tab[m].cp<cp)l=m+1;else r=m;}
    return l<glyphs&&tab[l].cp==cp?tab+l:tab;
}
static int width(const char *s,int z){
    int w=0;
    while(*s)w+=glyph(&s)->step;
    return w*z;
}
static void print(int x,int y,int z,Ink c,const char *s,int skew){
    while(*s){
        const Glyph *g=glyph(&s);
        const uint8_t *p=bitmap+24*g->index;
        for(int j=0;j<12;j++){
            int mask=p[2*j]*256+p[2*j+1];
            while(mask){
                int bit=__builtin_clz((unsigned)mask)-16;
                int xx=x+bit*z+(skew?(12-j)*z/4:0);
                if(z==1)span(xx,y+j,1,c);
                else rect(xx,y+j*z,z+skew,z,c);
                mask^=32768>>bit;
            }
        }
        x+=z*g->step;
    }
}
void text(int x,int y,int z,Ink c,const char *s){print(x,y,z,c,s,0);}
void mid(int x,int y,int z,Ink c,const char *s){print(x-width(s,z)/2,y,z,c,s,0);}
void right(int x,int y,int z,Ink c,const char *s){print(x-width(s,z),y,z,c,s,0);}
void logo(int x,int y,int z,Ink c,const char *s){
    int left=x-width(s,z)/2-z*2;
    print(left-3,y+3,z,PINK,s,1);
    print(left+3,y-2,z,BLUE,s,1);
    print(left,y,z,c,s,1);
}
void pill(int x,int y,int w,int h,Ink c,const char *s,int z){
    slash(x-4,y-3,w+6,h+8,10,BLACK);
    slash(x,y,w,h,8,c);
    mid(x+w/2+4,y+(h-12*z)/2,z,c==DEEP?IVORY:BLACK,s);
}
void render(uint16_t *ptr,int stride){
    fb=ptr;pitch=stride;
    if(v.scene==ARENA)arena();
    else menus();
    if(v.hintMs){
        const char *tips[]={"","墨量不足，往回划可撤销","划中敌人充电，八格可爆彩","先划过一个敌人，再松手",
            "先完成前面的街区","通关该区后开放逆光难度","继续通关，邀请新伙伴"};
        slash(94,376,292,31,7,BLACK);
        mid(243,385,1,GOLD,tips[v.hint]);
    }
    if(v.failed||ioError){
        rect(0,0,480,23,RED);
        mid(240,5,1,BLACK,ioError?"读取插画失败":"存档失败，请检查设备存储");
    }
}
