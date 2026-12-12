// Chroma Impact. The skyline moves slowly, the rails move faster,
// and the deck scrolls at exactly the fighter's speed under their feet.
#include <aster_imports.h>

typedef uint16_t Pixel;
enum { SKY_W=552, TOP=45, GROUND=291, FEET=324, BOTTOM=375, SHAKE=7,
       SKY_H=GROUND-TOP+SHAKE, DECK_H=BOTTOM-GROUND+SHAKE,
       COUNT=5, TILE_MAX=170, DECK_W=TILE_MAX*COUNT };
enum { PORT, MALL, TRAIN, SALT, TOWER, IRIS };
enum { STREET, INTERIOR, DUEL, TRANSIT };
enum { SIGN_W=116,SIGN_H=40 };
#define COL(r,g,b) (((r)>>3)<<11 | ((g)>>2)<<5 | ((b)>>3))
#define INK COL(13,9,27)
#define WARM COL(255,205,91)

typedef struct {
    Pixel low,high,neon,accent;
    int start,end,brightness;
} Palette;
static const Palette palette[]={
    {COL(16,19,43),COL(37,61,85),COL(21,215,228),COL(247,45,130),0,337,29},
    {COL(31,12,47),COL(73,37,78),COL(247,28,127),COL(248,185,41),31,346,25},
    {COL(17,13,42),COL(55,41,87),COL(164,118,255),COL(246,213,58),0,375,29},
    {COL(13,30,43),COL(41,86,86),COL(85,244,184),COL(209,240,80),13,307,26},
    {COL(20,24,54),COL(53,68,108),COL(120,221,252),COL(158,159,255),0,315,25},
    {COL(15,6,32),COL(51,29,69),COL(242,47,123),COL(115,216,252),96,382,30}
};
static Pixel sky[SKY_H][SKY_W],deck[DECK_H][DECK_W];
static int district,room;
static Palette scene;
// One shared cache holds a shipping container, neon store sign, passing train,
// pump, architectural lighting or mirror, depending on the current area.
static Pixel sign[SIGN_H][SIGN_W];
_Static_assert(sizeof sky+sizeof deck+sizeof sign+sizeof palette+sizeof scene+8<434*1024,"stage cache");

static inline int clampi(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
static inline int abs_i(int a){return a<0?-a:a;}
static inline int travel_limit(void){return room==TRANSIT?960:384;}
static inline int sky_scroll(int cam){return cam*58/travel_limit();}
// Blend RGB565 in two independent lanes, keeping t in [0,32].
static inline Pixel mix(Pixel a,Pixel b,int t){
    unsigned rb=(a&0xf81fu)*(32-t)+(b&0xf81fu)*t;
    unsigned g=(a&0x07e0u)*(32-t)+(b&0x07e0u)*t;
    return (Pixel)(((rb>>5)&0xf81f)|((g>>5)&0x07e0));
}
static inline int tile(int y){return clampi(120+(y-FEET)*7/8,96,TILE_MAX);}
static void city_layer(const Pixel *city,const Palette *p){
    // One scaling pass per location, with deeper shadows behind the fighters.
    uint16_t map[SKY_W];
    for(int x=0;x<SKY_W;x++)map[x]=(x*480)/SKY_W;
    for(int i=0;i<SKY_H;i++){
        int y=TOP-SHAKE+i,sy=p->start+i*(p->end-p->start)/SKY_H;
        int light=p->brightness-clampi((y-117)/11,0,15)-clampi((83-y)/6,0,7);
        const Pixel *row=city+sy*480;
        for(int x=0;x<SKY_W;x++){
            int v=light-clampi((abs_i(x-SKY_W/2)-185)/12,0,7);
            if(y>190&&(y&3)==0&&(x&3)==0)v-=2;
            if(room==DUEL)v-=clampi((y-124)/18,0,5);
            if(room==TRANSIT)v+=2;
            sky[i][x]=mix(p->low,row[map[x]],clampi(v,3,31));
        }
    }
}

// Architecture changes with the room: inside, the footsteps run across
// service grating, a dance floor, tactile paving or a private lift lobby.
static Pixel detail(const Palette *p,int col,int slab,int d,Pixel c,int ripple,unsigned rng){
    int inset=abs_i(col-60);
    switch(district){
    case PORT:
        if(room==INTERIOR){
            if(col>7&&col<113&&(d%19)>3){
                if((col+d*2)%14<3)c=INK;
                if((col+d*2)%14==4)c=mix(c,p->neon,8);
            }
            if(d==40||d==41)c=mix(c,WARM,12);
            break;
        }
        if(room==TRANSIT&&inset>48&&d>12&&d<53)c=mix(c,WARM,7);
        // fall through
    case MALL:
        if(room==INTERIOR){
            int u=col%40,line=d<20?d:d<39?d-20:d-39;
            if(u<1||line==0)c=p->low;
            else if((col/40+slab+(d>=20)+(d>=39))&1)c=mix(c,p->accent,4);
            else c=mix(c,p->neon,4);
            if(line==1||u==2)c=mix(c,p->neon,6);
        }else if(room==DUEL&&district==MALL){
            if((col/20+d/7+slab)%3==0)c=mix(c,p->accent,4);
            if(inset<3||d==40)c=mix(c,p->neon,18);
        }else{
            int r=abs_i(col-60+ripple/(slab%2?2:1));
            if(r<12+slab*2&&(rng>>26)>9)c=mix(c,slab%2?p->accent:p->neon,(rng>>30)+(d%7==1?6:1));
            if((rng>>22)<8)c=mix(c,p->neon,9);
            if(room==TRANSIT&&district==MALL&&inset<28)c=mix(c,p->accent,6);
        }
        break;
    case TRAIN:
        if(room==INTERIOR&&d>=9&&d<=19){
            c=mix(p->high,WARM,18);
            if((col%8)<3&&(d%4)<2)c=INK;
        }else if(room==DUEL||room==TRANSIT){
            if(d==15||d==51)c=p->neon;
            if(d==16||d==17||d==52||d==53)c=INK;
            if(col%40<8)c=mix(c,p->accent,5);
        }else if((col%30==1)&&d>16&&d<54)c=mix(c,p->low,14);
        break;
    case SALT:
        if(room==INTERIOR){
            if(d>11&&d<18)c=(col%16<5?INK:p->high);
            if(col%15<4&&d%5<2)c=mix(c,INK,12);
        }else{
            int r=abs_i(col-60+ripple);
            if((r+d*4+slab*8)%25<5)c=mix(c,p->neon,3);
            if((rng>>26)<6)c=mix(c,p->accent,3);
        }
        break;
    case TOWER:
        if(room==INTERIOR&&d>12&&d<55){
            int edge=d<34?d-13:54-d;
            c=edge==2||edge==4?mix(p->low,WARM,22):mix(INK,COL(183,30,69),edge<4?23:13);
            if(edge>6&&abs_i(col-60)+edge*3==65)c=mix(c,WARM,8);
        }else{
            if(inset>44)c=mix(c,p->neon,4);
            if(inset<4)c=mix(c,p->accent,5);
            if(inset==27)c=mix(c,p->neon,3);
        }
        break;
    case IRIS:{
        int band=(col+(slab%2?d:-d)*2+240)%60;
        if(band<26)c=mix(c,p->accent,3);
        if(band<2)c=mix(c,p->neon,15);
        if(room==INTERIOR&&col%22<2)c=mix(c,p->accent,7);
        break;
    }
    }
    return c;
}

// Every row of this deck is a cyclic slice of the same five slabs. Their
// width at the feet is 120 world pixels. One wrap suffices at the horizon.
static void pavement(const Palette *p){
    unsigned rng=76239u;
    for(int y=GROUND;y<BOTTOM+SHAKE;y++){
        const int w=tile(y),n=w*COUNT,d=y-GROUND;
        Pixel base=mix(p->high,p->low,clampi(d/3,0,29));
        Pixel rim=mix(p->high,p->neon,10);
        Pixel *row=deck[d];
        int ripple=(int)((rng>>22)&31)-16;
        for(int x=0;x<n;x++){
            rng=1664525u*rng+1013904223u;
            int band=x/w,u=x-band*w;
            int col=u*120/w;
            Pixel c=detail(p,col,band,d,base,ripple,rng);
            if(d==20||d==57||u==0)c=mix(c,INK,22);
            if(d==21||d==58||u==1)c=mix(c,p->neon,5);
            if(d<9)c=d==0||d==8?INK:d==1?rim:p->low;
            if(d>2&&d<6&&col>11&&col<37)c=mix(p->neon,p->low,7);
            if(d==10||d==11)c=mix(c,p->neon,d==10?7:2);
            if(d>=64&&d<=73){
                int mask=(col+d-64)%24;
                if(district==TRAIN||district==PORT){
                    c=mask<12?INK:mix(p->low,district==TRAIN?p->accent:p->neon,15);
                }else if(district==SALT){
                    if(mask<7)c=mix(p->high,p->accent,12);
                }else if(d==64||d==68||d==69)c=mix(p->low,p->neon,20);
            }
            if(d>=77)c=mix(c,INK,15);
            if((d==16||d==53)&&(col==6||col==113))c=rim;
            row[x]=c;
        }
    }
}

typedef struct {Pixel *fb;int pitch;} Surface;
static inline void dot(Surface s,int x,int y,Pixel c){
    if((unsigned)x<480u&&y>=TOP&&y<BOTTOM)s.fb[y*s.pitch+x]=c;
}
static __attribute__((noinline)) void box(Surface s,int x,int y,int w,int h,Pixel c){
    int endx=clampi(x+w,0,480),endy=clampi(y+h,TOP,BOTTOM);
    x=clampi(x,0,480);y=clampi(y,TOP,BOTTOM);
    for(int j=y;j<endy;j++){
        Pixel *q=s.fb+j*s.pitch;
        for(int i=x;i<endx;i++)q[i]=c;
    }
}
// Draw once into a narrow repeated landmark. Its interior is opaque so
// scrolling it is a clipped row copy, independent of its illustration detail.
// Do not inline the many constant-size panels into individual stores at -O3.
static __attribute__((noinline)) void fill(int x,int y,int w,int h,Pixel c){
    for(int j=clampi(y,0,SIGN_H);j<clampi(y+h,0,SIGN_H);j++)
        for(int i=clampi(x,0,SIGN_W);i<clampi(x+w,0,SIGN_W);i++)sign[j][i]=c;
}
static void roundel(int x,int y,int radius,Pixel c){
    for(int j=-radius;j<=radius;j++){
        int a=radius;
        while(j*j+a*a>radius*radius)a--;
        fill(x-a,j+y,2*a+1,1,c);
    }
}
static void landmark(const Palette *p){
    Pixel lit=mix(p->neon,p->high,9),warm=mix(p->accent,p->high,7);
    Pixel body=mix(p->high,p->low,13);
    fill(0,0,SIGN_W,SIGN_H,INK);
    fill(2,2,112,36,body);
    fill(2,2,112,1,lit);
    switch(district){
    case PORT:{
        // Corrugated steel, paint wear, square fittings and freight seals.
        Pixel amber=mix(p->low,WARM,18);
        fill(3,4,110,30,mix(p->low,WARM,12));
        for(int x=6;x<111;x+=9){
            fill(x,5,4,28,mix(INK,WARM,6));fill(x,5,1,28,amber);
            fill(x,33,6,2,p->low);
        }
        for(int x=3;x<114;x+=107){
            fill(x,3,3,33,INK);fill(x,4,2,31,amber);
            for(int y=3;y<36;y+=28)fill(x,y,3,3,INK);
        }
        fill(13,9,28,18,p->low);
        for(int i=0;i<3;i++)for(int j=0;j<12;j++){
            fill(22+i*7-abs_i(6-j),12+j,4,1,WARM);
        }
        fill(90,22,13,8,body);
        for(int j=0;j<3;j++)fill(91,23+2*j,9-j*2,1,lit);
        break;
    }
    case MALL:
        // A hanging sneaker, a homecoming motif from the district story.
        fill(4,4,108,32,p->low);fill(6,5,104,30,INK);
        fill(5,35,106,1,warm);
        for(int x=12;x<108;x+=90)for(int j=0;j<5;j++)fill(x,8+j*5,3,2,warm);
        fill(36,25,46,4,warm);fill(37,27,44,2,lit);
        fill(36,11,13,13,lit);fill(46,15,13,10,lit);
        for(int i=0;i<8;i++)fill(54,16+i,8+i*3,1,lit);
        fill(40,11,6,4,INK);
        for(int i=0;i<10;i++)fill(45+i,21-i/2,3,2,warm);
        fill(60,21,3,2,INK);fill(65,22,3,2,INK);
        break;
    case TRAIN:
        // Subway cars stream past in the distance. Warm window slits,
        // cool glass and a recurring pair of doors produce a readable beat.
        fill(1,4,114,25,p->high);fill(0,28,115,3,lit);
        fill(0,32,114,1,warm);fill(3,34,110,2,p->low);
        for(int i=0;i<5;i++){
            int x=5+22*i;
            fill(x,7,19,i==2?26:17,INK);
            fill(x+1,8,17,14,mix(p->high,lit,13));
            for(int j=0;j<11;j++)fill(x+2+j,19-j,4,1,p->high);
            fill(x+1,8,17,2,mix(warm,p->high,16));
            if(i==2)fill(x+8,8,2,24,INK);
        }
        for(int i=0;i<2;i++)fill(10+i*83,36,13,2,p->high);
        break;
    case SALT:
        fill(5,7,106,25,INK);
        for(int i=0;i<2;i++){
            int y=10+i*12;
            fill(0,y,116,8,p->high);fill(0,y+1,116,2,lit);
            fill(0,y+6,116,2,p->low);
        }
        for(int i=0;i<4;i++){
            int x=8+i*32;
            fill(x,6,6,26,INK);fill(x,8,3,23,body);fill(x,9,2,2,warm);
        }
        roundel(56,20,19,INK);roundel(56,20,16,mix(p->neon,INK,16));
        roundel(56,20,14,p->low);roundel(56,20,11,lit);
        roundel(56,20,9,INK);roundel(56,20,7,body);
        roundel(56,20,3,warm);
        for(int i=0;i<9;i++)fill(56+i,20-i,2,1,WARM);
        break;
    case TOWER:
        fill(5,5,106,30,INK);
        for(int j=0;j<11;j++){
            fill(46+j,20-j,3,2,lit);fill(57+j,10+j,3,2,WARM);
            fill(46+j,21+j,3,2,WARM);fill(57+j,31-j,3,2,lit);
        }
        for(int i=0;i<4;i++){
            fill(9,14+4*i,28-i*4,2,lit);fill(79+i*4,14+4*i,28-i*4,2,lit);
        }
        fill(5,35,106,1,lit);break;
    case IRIS:
        for(int j=0;j<35;j++){
            int u=abs_i(j-17);
            fill(4,3+j,108,1,INK);
            for(int i=0;i<3;i++)fill(22+36*i-u,3+j,1+2*u,1,i%2?warm:lit);
            for(int i=0;i<3;i++)fill(20+36*i-u/2,3+j,6+u,1,p->low);
        }
        break;
    }
}
void stage_init(int index,int location,const uint16_t *city){
    room=clampi(location,STREET,TRANSIT);
    district=clampi(index,PORT,IRIS);
    scene=palette[district];
    if(room==INTERIOR){
        scene.start=54;
        scene.end=382;
        scene.high=mix(scene.high,scene.accent,5);
        if(district==PORT||district==TOWER)scene.accent=WARM;
        if(district==IRIS)scene.neon=COL(170,94,255);
    }else if(room==DUEL){
        scene.start=0;
        scene.end=312; // boss pages are 480x320
        scene.brightness=district==SALT||district==TOWER?24:27;
        scene.low=mix(scene.low,COL(76,10,52),7);
        scene.high=mix(scene.high,scene.accent,5);
        if(district==PORT||district==IRIS)scene.neon=COL(247,56,146);
    }else if(room==TRANSIT){
        scene.start=district==IRIS?127:111;
        scene.end=447;
        scene.high=mix(scene.high,scene.neon,5);
        scene.neon=mix(scene.neon,WARM,9);
    }
    city_layer(city,&scene);
    pavement(&scene);
    landmark(&scene);
}

static void facade(Surface s,int left,int top){
    int skip=clampi(-left,0,SIGN_W),count=clampi(480-left,0,SIGN_W)-skip;
    if(count<=0)return;
    int first=clampi(TOP-top,0,SIGN_H),last=clampi(BOTTOM-top,0,SIGN_H);
    for(int y=first;y<last;y++)
        __builtin_memcpy(s.fb+(top+y)*s.pitch+left+skip,sign[y]+skip,count*2);
}
static int triangle(int v,int n){return abs_i(v%(2*n)-n);}

static void landmarks(Surface s,int scroll,int t,int dx,int dy,const Palette *p){
    int y=GROUND+dy;
    int horizon=scroll*3/5-dx,near=scroll*7/8-dx;
    int pulse=triangle(t/43,16);
    Pixel glow=mix(p->high,p->accent,12+pulse);
    if(district==TRAIN){
        if(room==DUEL)return;
        // Cars clear the screen in just over two seconds; leave enough
        // time between trains to see the unbroken city panorama.
        int duration=room==INTERIOR?4650:7400;
        int start=476-(t%duration)/2-horizon/3;
        if(start>-6*SIGN_W&&start<480){
            for(int i=0;i<6;i++){
                int x=start+i*SIGN_W;
                facade(s,x,y-54);
                if(i==0){
                    box(s,x,y-30,11,2,WARM);
                    box(s,x-8,y-30,9,1,p->accent);
                }
            }
        }
        return;
    }
    if(room==DUEL)return;
    if(district==SALT){
        int x=room==STREET?489:72;
        x-=horizon;
        facade(s,x,y-40);
        for(int i=0;i<9;i++){
            int age=(i*11+t/24)%67;
            int tx=x+14+age/4+triangle(i*11+t/61,8);
            int ty=y-40-age;
            if(tx>0&&tx<480)box(s,tx,ty,3+age/13,2,mix(p->high,p->neon,17-age/5));
        }
        if(room!=STREET)facade(s,534-horizon,y-40);
        if(room==TRANSIT)facade(s,762-horizon,y-40);
        return;
    }
    if(district==PORT&&room==INTERIOR){
        for(int i=0;i<3;i++)facade(s,24+i*SIGN_W-horizon,y-40);
        facade(s,37-horizon,y-80);
        return;
    }
    if((district==IRIS||district==TOWER)&&room==STREET)return;
    int x=(room==TRANSIT?75:62)-near;
    if(district==MALL)x+=41;
    if(district==PORT)x+=triangle(t/75,15);
    int anchor=TOP+dy+26;
    if(district==MALL)anchor+=24;
    if(room==TRANSIT)anchor+=8;
    for(int i=0;i<(room==TRANSIT?3:2);i++,x+=443){
        if(x>=480||x<=-SIGN_W)continue;
        if(district==PORT){
            for(int j=0;j<34;j++){
                box(s,x+11+j,anchor-j,3,1,INK);
                box(s,x+102-j,anchor-j,3,1,INK);
            }
        }else{
            box(s,x+10,TOP,3,anchor-TOP,INK);
            box(s,x+SIGN_W-12,TOP,3,anchor-TOP,INK);
        }
        facade(s,x,anchor);
        box(s,x+17,anchor+SIGN_H,52,2,glow);
        box(s,x+70,anchor+SIGN_H,25,2,p->neon);
    }
}

// The foreground passes faster than the character plane, but only intrudes
// into the lip of the walkway, clear of the fighters' feet and landing cues.
static void near_edge(Surface s,int cam,int t,int dx,int dy,const Palette *p){
    int offset=cam*5/4-dx;
    int pitch=room==TRANSIT?253:346;
    for(int i=0;i<7;i++){
        int x=66+pitch*i-offset;
        if(x<-75||x>495)continue;
        int y=BOTTOM-17+dy;
        if(district==SALT||district==IRIS){
            for(int k=0;k<3;k++){
                int h=k==1?23:14-k;
                for(int j=0;j<h;j++){
                    int w=clampi(j/2,1,8),u=x+13*k+(h-j)*(k-1)/2;
                    box(s,u-w,BOTTOM+dy-h+j,w,1,p->high);
                    box(s,u,BOTTOM+dy-h+j,w+1,1,INK);
                    dot(s,u-w,BOTTOM+dy-h+j,p->neon);
                }
            }
        }else if(district==TOWER){
            for(int k=0;k<11;k++)box(s,x+k,y+7+k,68,1,k==0?p->neon:INK);
            box(s,x+13,y+10,22,1,p->high);
        }else{
            box(s,x-3,y+8,69,16,INK);
            box(s,x,y+3,63,7,INK);
            box(s,x+5,y+3,51,1,p->high);
            for(int k=0;k<4;k++){
                Pixel c=(t/168+i)%4==k?p->accent:mix(p->low,p->neon,11);
                box(s,x+7+13*k,y+7,10,3,c);
            }
        }
    }
}

// Beacon positions are in the corresponding 480x320 comic panel, rather
// than in screen space. Small flares stay attached to the moving illustration.
static void beacons(Surface s,int cam,int t,int dx,int dy,const Palette *p){
    static const int16_t anchors[6][3][2]={
        {{285,103},{318,12},{114,49}},{{233,142},{383,28},{310,120}},
        {{189,162},{274,145},{343,186}},{{251,84},{381,164},{448,217}},
        {{198,68},{329,81},{156,95}},{{342,163},{381,120},{369,234}}
    };
    int origin=dx-SHAKE-sky_scroll(cam);
    for(int i=0;i<3;i++){
        int x=origin+anchors[district][i][0]*SKY_W/480;
        int y=TOP-SHAKE+dy+anchors[district][i][1]*SKY_H/p->end;
        int a=triangle(t/36+11*i,23);
        if(a<9)continue;
        int length=(a-8)*(i?1:2);
        Pixel color=mix(p->high,district==PORT?WARM:COL(170,246,255),a+6);
        box(s,x-length,y,length*2,1,mix(p->high,color,13));
        box(s,x-length/3,y,2*length/3+1,1,color);
        box(s,x,y-length/3,1,length*2/3+1,color);
        box(s,x-1,y-1,3,3,COL(248,248,220));
    }
}

// Right-hand portal slides into view as the camera reaches the end of the
// physical runway. The playfield and interaction cues stay in front of it.
static void gateway(Surface s,int cam,int t,int dx,int dy,const Palette *p){
    if(room==DUEL)return;
    int left=347+(travel_limit()-cam)*15/16+dx;
    int y=TOP+dy,base=GROUND+dy;
    if(left>=480)return;
    Pixel glow=mix(p->high,p->neon,18+triangle(t/42,13));
    box(s,left,TOP,17,base-TOP,INK);
    box(s,left+4,TOP,7,base-TOP,p->high);
    box(s,left+11,y+56,3,139,glow);
    box(s,left+112,TOP,17,base-TOP,INK);
    box(s,left+113,y+56,3,139,glow);
    box(s,left+120,TOP,6,base-TOP,p->high);
    box(s,left,TOP,129,37+dy,INK);
    for(int j=0;j<24;j++){
        box(s,left+17,y+37+j,24-j,1,INK);
        box(s,left+88+j,y+37+j,24-j,1,INK);
        dot(s,left+40-j,y+37+j,p->neon);
        dot(s,left+88+j,y+37+j,p->neon);
    }
    for(int i=0;i<5;i++){
        int x=left+10+i*23;
        box(s,x,y+13,17,9,p->high);
        box(s,x+2,y+15,13,4,(t/125)%5==i?p->accent:glow);
    }
    box(s,left+40,y+36,48,2,p->neon);
    for(int i=0;i<2;i++){
        int x=left+103*i;
        box(s,x,base-36,26,36,INK);
        box(s,x+3,base-33,20,17,p->high);
        for(int j=0;j<3;j++)box(s,x+6,base-30+j*4,14,2,glow);
    }
    for(int j=0;j<3;j++)box(s,left+23,base+1+3*j,84,2,j==1?p->low:glow);
}

static void rail(Surface s,int cam,int t,int dx,int dy,const Palette *p){
    int y=GROUND+dy;
    Pixel rim=mix(p->high,p->neon,10);
    int scroll=cam*3/5-dx;
    if(room==DUEL||(room==INTERIOR&&district==PORT))return;
    // A white glass balustrade at the spire, black cargo guards at the port.
    if(district==PORT||district==SALT||district==TOWER){
        Pixel bar=district==TOWER?p->high:INK;
        box(s,0,y-21,480,4,bar);
        box(s,0,y-22,480,1,rim);
        box(s,0,y-10,480,2,bar);
        for(int x=24-scroll%122;x<480;x+=122){
            box(s,x,y-27,10,27,bar);
            box(s,x+2,y-23,2,21,p->high);
            box(s,x-2,y-5,14,5,bar);
            box(s,x+1,y-26,8,3,district==PORT?WARM:p->neon);
            if(district==SALT)box(s,x+1,y-18,7,5,p->accent);
        }
    }else if(district==TRAIN){
        box(s,0,y-11,480,10,INK);
        box(s,0,y-14,480,2,p->high);
        for(int x=-90-((scroll+t/2)%134);x<480;x+=134){
            box(s,x,y-9,77,2,p->neon);
            box(s,x,y-9,12,2,p->accent);
        }
    }else if(district==MALL){
        for(int x=5-scroll%109;x<480;x+=109){
            box(s,x,y-18,9,18,INK);box(s,x+1,y-15,7,4,p->accent);
            box(s,x+2,y-8,5,6,p->high);
        }
    }else{
        for(int i=0;i<2;i++){
            int u=115+i*80-cam/3+dx+((t/22)%320);
            for(int j=-1;j<2;j++)box(s,u+j*320,y-2,55,2,i?p->neon:p->accent);
        }
    }
}

static void weather(Surface s,int cam,int t,int dx,int dy,const Palette *p){
    if(room==INTERIOR&&district==PORT){
        for(int i=0;i<21;i++){
            int age=(t/13+43*i)%208;
            int x=(i*83+500-cam/3-age/5)%500,y=66+age;
            if(age<163)box(s,x+dx,y+dy,1,3,i%2?WARM:p->neon);
        }
    }else if(district==PORT){
        Pixel rain=mix(p->high,p->neon,12);
        for(int i=0;i<42;i++){
            int x=(133*i+503-t/28-cam/2)%503;
            if(x<0)x+=503;
            int y=41+(197*i+t/(i%2?3:5))%273;
            for(int k=0;k<5+i%4;k++)dot(s,x-k/3+dx,y+k+dy,rain);
        }
        for(int i=0;i<7;i++){
            int age=(t/40+i*11)%24;
            if(age<7){
                int x=(83*i+960-cam+317)%480;
                box(s,x-age,310+i*7+dy,2*age+1,1,rain);
            }
        }
    }else if(district==IRIS&&room!=DUEL){
        int cx=276-(7+sky_scroll(cam))+dx,cy=165+dy;
        for(int i=0;i<38;i++){
            int age=(t/7+59*i)%190;
            int vx=(i*37%25)-12,vy=(i*61%23)-11;
            int x=cx+vx*age/15,y=cy+vy*age/25;
            Pixel c=(i&1)?p->accent:p->neon;
            int len=1+age/55;
            box(s,x-len,y,2*len+1,1,c);box(s,x,y-len,1,2*len+1,c);
        }
    }else{
        for(int i=0;i<24;i++){
            int x=(i*127+1002-cam*3/5+(district==TOWER?0:t/31))%501;
            int y=47+(i*97+t/(5+i%5))%239;
            if(district!=MALL)y=333-y;
            int pulse=abs_i((t/72+i*7)%28-14);
            Pixel c=mix(p->high,i%3?p->neon:p->accent,pulse+10);
            if(district==MALL){
                box(s,x+dx,y+dy,2+i%4,2,c);
                dot(s,x+dx-1,y+dy+2,c);
            }else if(district==TRAIN){
                box(s,x+dx,y+dy,4+i%6,1,c);
            }else{
                box(s,x+dx,y+dy,2,2,c);
                if(pulse>=12){
                    box(s,x-2+dx,y+dy,6,1,c);
                    box(s,x+dx,y-2+dy,1,6,c);
                }
            }
        }
    }
}

void stage_draw(uint16_t *fb,int pitch,int cam,int t,int shakeX,int shakeY){
    int dx=clampi(shakeX,-SHAKE,SHAKE),dy=clampi(shakeY,-SHAKE,SHAKE);
    cam=clampi(cam,0,travel_limit());
    int offset=SHAKE+sky_scroll(cam)-dx;
    Pixel *dst=fb+TOP*pitch;
    for(int y=TOP;y<GROUND+dy;y++){
        __builtin_memcpy(dst,sky[y-TOP+SHAKE-dy]+offset,480*sizeof(Pixel));
        dst+=pitch;
    }
    for(int y=GROUND+dy;y<BOTTOM;y++){
        int row=y-GROUND-dy,w=tile(y-dy),n=w*COUNT;
        int start=((cam+240)*w/120-240+n-dx)%n;
        const Pixel *src=deck[row];
        int a=n-start;
        if(a>=480)__builtin_memcpy(dst,src+start,480*sizeof(Pixel));
        else{
            __builtin_memcpy(dst,src+start,a*sizeof(Pixel));
            __builtin_memcpy(dst+a,src,(480-a)*sizeof(Pixel));
        }
        dst+=pitch;
    }
    const Palette *p=&scene;
    Surface surface={fb,pitch};
    landmarks(surface,cam,t,dx,dy,p);
    rail(surface,cam,t,dx,dy,p);
    if(room==DUEL)beacons(surface,cam,t,dx,dy,p);
    gateway(surface,cam,t,dx,dy,p);
    weather(surface,cam,t,dx,dy,p);
    near_edge(surface,cam,t,dx,dy,p);
}
