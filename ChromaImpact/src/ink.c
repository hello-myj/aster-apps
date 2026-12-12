#include "ink.h"
#include "atlas.h"
#include "unpack.h"
#include "season.h"

const Ink dye[7]={BLUE,PINK,GOLD,RGB(255,129,35),MINT,RGB(183,126,255),IVORY};
static Ink *fb;
static int pitch;
// stage_init copies the city into independent parallax layers. After that
// the menu image buffer holds a single runner, never all three banks.
static union {
    Ink page[480*480];
    uint32_t index[480*480/2];
} scene_pixels;
#define art scene_pixels.page
static Ink face[240*320];
static uint32_t atlas[(ATLAS_BYTES+3)/4];
// The indexed image is dead after expansion. Reuse its staging area for the
// control deck until the next asset read. No extra PSRAM or per-frame I/O.
static union {
    struct {Ink pal[3][64];uint8_t pix[480*480];};
    struct {Ink colors[256];uint8_t data[480*480];} indexed;
    Ink deck[480*105];
} source;
static bool deck_ready;
static int cached=-1,portrait=-1;
static bool ioError;
typedef struct {uint32_t cp;uint16_t index;uint8_t step,pad;} Glyph;
static uint32_t font[24584];
static uint8_t *bitmap;
static int glyphs;
static Ink sigils[150*150+176*176+158*158+64*64];
static struct {Ink pal[256]; uint8_t pix[480*120];} panel[2];

bool init_graphics(void){
    const char *file="/assets/res/font.bin";
    if(!read_file(file,0,font,32)||font[0]!=0x46574e43||font[3]>3072||font[6]!=24)return false;
    glyphs=font[3];
    bitmap=(uint8_t *)font+32+glyphs*8;
    return read_file(file,32,font+8,glyphs*32)&&unpack_asset("/assets/res/actors.bin",0,atlas,ATLAS_BYTES)&&
        unpack_asset("/assets/res/encore.bin",12,panel,sizeof panel)&&
        read_file("/assets/res/omens.bin",0,sigils,sizeof sigils);
}

static int fetch(int k){
    deck_ready=false;
    int len=k<9?230400:k<21?153600:76800;
    if(!unpack_asset("/assets/res/book.bin",k,&source,len*3/4+384)){
        ioError=true;return 0;
    }
    for(int end=len;end>0;end-=4){
        int p=(end/4-1)*3;
        unsigned value=source.pix[p]|(source.pix[p+1]<<8)|(source.pix[p+2]<<16);
        for(int j=0;j<4;j++)source.pix[end-4+j]=(value>>(6*j))&63;
    }

    return len;
}
void backdrop(int k){
    if(cached==k)return;
    int len=fetch(k);
    if(!len)return;
    cached=k;
    for(int i=0;i<len;i++)art[i]=source.pal[0][source.pix[i]];
}

void road_art(int d,bool memory){
    int key=(memory?60:50)+d;
    if(cached==key)return;
    int pixels=480*(memory?320:480),len=pixels+512;
    deck_ready=false;
    if(!unpack_asset("/assets/res/prints.bin",d+(memory?6:0),&source,len)){ioError=true;return;}
    for(int i=0;i<pixels;i++)art[i]=source.indexed.colors[source.indexed.data[i]];
    cached=key;
}
void path_art(int d){
    if(cached==70+d)return;
    deck_ready=false;
    const int len=480*320+512;
    if(!unpack_asset("/assets/res/encore.bin",6+d,&source,len)){ioError=true;return;}
    for(int i=0;i<480*320;i++)art[i]=source.indexed.colors[source.indexed.data[i]];
    cached=70+d;
}
static bool runner_valid;
static bool runner_load(void){
    static const char path[]="/assets/res/actors.bin";
    int n=unpack_length(path,1+R.fighter);
    if(n<128||n>(int)sizeof art||n%2)return false;
    cached=-1;
    if(!unpack_asset(path,1+R.fighter,art,n))return false;
    unsigned off=0,end=(unsigned)n;
    unsigned p=64;
    for(int i=0;i<32;i++){
        if(scene_pixels.index[i]!=p||p+2>(end-off)/2)return false;
        unsigned pivot=art[p++],h=art[p++];
        if(pivot!=84||h<75||h>144)return false;
        for(unsigned y=0;y<h;y++){
            unsigned last=0;
            for(;;){
                if(p>=(end-off)/2)return false;
                unsigned run=art[p++];
                if(run==65535u)break;
                unsigned start=run>>8,n=run&255;
                if(!n||start<last||start+n>172)return false;
                last=start+n;p+=n;
            }
        }
    }
    return p==(end-off)/2;
}
void prep_stage(void){
    int scenery=R.room;
    if(R.mode==TRIAL&&R.leg==1){road_art(R.d,false);scenery=1;}
    else if(R.mode==TRIAL&&R.leg==2){path_art(R.d);scenery=2;}
    else if(R.mode==STORY&&R.room==1&&(R.leg==3||(R.leg==1&&R.path))){
        path_art(R.d);scenery=2;
    }else if(R.mode==STORY&&R.room==1&&R.leg==4){
        backdrop(9+R.d*2);scenery=2;
    }else if(R.mode==STORY&&R.room==1&&R.leg==1){
        backdrop(2+R.d);scenery=0;
    }else if(R.room==1)road_art(R.d,false);
    else if(R.room==2){backdrop(10+R.d*2);boss_load(R.d);}
    else backdrop(2+R.d);
    stage_init(R.d,scenery,art);
    portrait_ready(hero_face());
    runner_valid=runner_load();
    if(runner_valid&&showcase)aster_printf("stride bank ready fighter=%d poses=32\n",R.fighter);
    if(!runner_valid)aster_printf("impact stride data unavailable\n");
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
    blit(0,y,480,cached<9||(cached>=50&&cached<60)?480:320,art,480);
}
void film_page(int shift){
    blit(shift,80,480,320,art+(cached==8?80*480:0),480);
}
// Diagonal comic insert. Read a crop of the smoothed panel or the resident
// portrait. Never cover either combatant with a full-screen still.
void flash_crop(int i,int x,int y,int w,int h,int pan,int dir){
    if(w<2||h<2||w>250||h>76||i>=2)return;
    int center=((int[]){135,120,98,106,132})[R.fighter];
    int eye=((int[]){131,110,105,89,143})[R.fighter];
    int sw=i<0?164:312,sh=i<0?46:78;
    int start=clamp((i<0?center:240)-sw/2+pan,0,(i<0?240:480)-sw);
    int top=i<0?eye-sh/2:22;
    for(int j=0;j<h;j++){
        int row=y+j,sy=top+j*sh/h,left=x+(h-j)*24/h;
        if(row<45||row>=375)continue;
        Ink *out=fb+row*pitch;
        for(int k=max(0,-left);k<min(w,480-left);k++){
            int pos=start+(dir<0?w-k-1:k)*sw/w;
            out[left+k]=i<0?face[240*sy+pos]:panel[i].pal[panel[i].pix[sy*480+pos]];
        }
    }
}
// Alpha-keyed RGB565 art, with integer sampling. The sigils are
// independent of the actor atlas and loaded only once at startup.
void omen(int id,int x,int y,int size,int sine,int cosine,int split){
    static const int offsets[]={0,22500,53476,78440};
    static const int side[]={150,176,158,64};
    if((unsigned)id>=4||size<4||size>236)return;
    int n=side[id],r=size/2;
    const Ink *pixel=sigils+offsets[id];
    int dx=n*1024*cosine/(size*100),dy=n*1024*sine/(size*100);
    int bound=sine?r+r/3:r;
    for(int j=max(51-y,-bound);j<=min(366-y,bound);j++){
        int slide=split?(j<(x-240)*(-1)/5?-split:split):0;
        int lo=max(-bound,-x-slide),hi=min(bound,479-x-slide);
        int u=n*512+lo*dx+j*dy,v=n*512-lo*dy+j*dx;
        Ink *row=fb+(y+j)*pitch;
        for(int i=lo;i<=hi;i++,u+=dx,v-=dy){
            unsigned a=(unsigned)u>>10,b=(unsigned)v>>10;
            if(a<(unsigned)n&&b<(unsigned)n){
                Ink c=pixel[b*n+a];if(c)row[x+i+slide]=c;
            }
        }
    }
}
void split_field(int distance,int phase){
    int n=clamp(distance,0,26);
    if(!n)return;
    // Copy each scanline before separating the two sides of the cut.
    Ink rgb[480];
    for(int y=48;y<362;y++){
        Ink *p=fb+y*pitch;
        memcpy(rgb,p,sizeof rgb);
        int at=(303-y)*480/106;
        for(int x=0;x<480;x++){
            int from=x<at?x+n:x-n;
            if(mag(x-at)<n)p[x]=phase<3?IVORY:BLACK;
            else p[x]=rgb[clamp(from,0,479)];
        }
    }
}
// Rei reverses the stage colours in a travelling annulus. The foreground
// actors are drawn on top of the exposed film, so both remain readable.
void negative_wave(int cx,int cy,int tick){
    if(tick<0||tick>29||save.still)return;
    int radius=18+tick*14,inner=max(0,radius-113);
    for(int j=max(51,cy-radius);j<min(cy+radius,369);j++){
        int y2=sq(j-cy),x=0;
        while(x<radius&&sq(x)+y2<sq(radius))x+=2;
        int hole=0;
        while(hole<inner&&sq(hole)+y2<sq(inner))hole+=2;
        Ink *row=fb+j*pitch;
        for(int k=max(0,cx-x);k<min(480,cx+x);k++){
            if(mag(k-cx)<hole)continue;
            Ink p=row[k];
            int lum=((p>>11)*3+((p>>6)&31)*5+(p&31)*2)/10;
            row[k]=lum<11?RGB(218,255,253):lum<19?BLUE:lum<24?PINK:BLACK;
        }
    }
}
void deck_restore(void (*draw_idle)(void)){
    if(!deck_ready){
        draw_idle();
        for(int y=0;y<105;y++)
            __builtin_memcpy(source.deck+y*480,fb+(375+y)*pitch,960);
        deck_ready=true;
    }else blit(0,375,480,105,source.deck,480);
}
void portrait_ready(int k){
    if(portrait!=k){
        if(!fetch(21+k))return;
        for(int i=0;i<240*320;i++)face[i]=source.pal[0][source.pix[i]];
        portrait=k;
    }
}
void mug(int k,int x,int y,int top,int h){
    portrait_ready(k);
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
// Runs are clipped on the fly, with a flat tint for hit-flash and dodge echoes.
static void draw_runs(const Ink *p,int x,int foot,bool flip,Ink tint){
    int pivot=*p++,h=*p++,y=foot-h;
    for(;y<foot&&y<480;y++,p++){
        while(*p!=65535){
            int n=*p&255,dx=(*p>>8)-pivot; ++p;
            int a=flip?x-dx-n:x+dx;
            int lo=max(0,-a),hi=min(n,480-a);
            if(y>=0&&lo<hi){
                Ink *row=fb+y*pitch;
                if(tint)span(a+lo,y,hi-lo,tint);
                else if(!flip)memcpy(row+a+lo,p+lo,(hi-lo)*2);
                else for(int i=lo;i<hi;i++)row[a+i]=p[n-i-1];
            }
            p+=n;
        }
    }
}

void sprite(int k,int x,int foot,int dir,Ink tint){
    if(k<0||k>=ATLAS_COUNT)return;
    draw_runs((const Ink *)atlas+atlas[k],x,foot,(k<16||(k>=38&&k<70)||k>=92)?dir<0:dir>0,tint);
}
void run_sprite(int x,int foot,int dir,int distance,Ink tint){
    if(!runner_valid||cached!=-1){
        sprite(hero_sprite(2+(distance/40)%2),x,foot,dir,tint);
        return;
    }
    int sample=(distance+2)/5,frame=sample%32;
    // Lock the planted sneaker to its world contact between baked samples.
    int offset=frame%16<=9?distance-5*sample:0;
    draw_runs(art+scene_pixels.index[frame],x-dir*offset,foot,dir<0,tint);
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
    boss_target(ptr,stride);
    if(v.scene==ARENA){
        stage_draw(fb,pitch,g.cam,g.step*16,g.sx,g.sy);
        arena();
    }else menus();
    if(v.failed||ioError){
        rect(0,0,480,23,RED);
        mid(240,5,1,BLACK,ioError?"读取插画失败":"存档失败，请检查设备存储");
    }
}
