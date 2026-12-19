#include "paint.h"
static aster_handle_t surface;
static Color *pixels;
static int pitch,side;
int edge;
static Color page[480*480];
static int pageId=-1;
static uint8_t atlas[418104] __attribute__((aligned(4)));
static uint8_t font[420000] __attribute__((aligned(4)));
static const uint8_t *letters[3][600];
static uint32_t glyphs;
int readfile(const char *path,void *dst,int size,int offset){
    aster_handle_t f;
    if(aster_fs_open(path,strlen(path),ASTER_FS_O_RDONLY,&f)<0)return -1;
    int n=0;
    if(!offset||aster_fs_seek(f,offset,ASTER_FS_SEEK_SET)>=0){
        while(n<size){
            int r=aster_fs_read(f,(uint8_t*)dst+n,min2(32768,size-n));
            if(r<=0)break;
            n+=r;
        }
    }
    aster_fs_close(f);return n;
}
int paint_init(void){
    aster_display_info_t info={.size=sizeof(info),.version=1};
    int r=aster_display_get_info(0,&info,sizeof(info));
    if(r<0)return r;
    side=info.app_width;
    if((side!=460&&side!=480)||info.app_height!=(uint32_t)side)return ASTER_ENOTSUP;
    edge=(side-460)/2;
    if(readfile("/assets/res/sprites.bin",atlas,sizeof(atlas),0)!=sizeof(atlas))return ASTER_EIO;
    int n=readfile("/assets/res/glyphs.bin",font,sizeof(font),0);
    if(n<4)return ASTER_EIO;
    glyphs=*(uint32_t*)font;
    if(!glyphs||glyphs>600)return ASTER_EIO;
    int off=4+4*glyphs;
    FOR(s,3)for(uint32_t i=0;i<glyphs;i++){
        if(off+5>n)return ASTER_EIO;
        const uint8_t *p=font+off;
        letters[s][i]=p;
        off+=5+(p[0]*p[1]+1)/2;
    }
    if(off!=n)return ASTER_EIO;
    aster_surface_desc_t desc={.size=sizeof(desc),.version=1,.width=side,.height=side,.format=ASTER_PIXEL_RGB565};
    return aster_surface_create(&desc,sizeof(desc),&surface);
}
int begin(void){
    aster_surface_buffer_t b={.size=sizeof(b),.version=1};
    if(aster_surface_acquire(surface,&b,sizeof(b))<0||!b.ptr||b.format!=ASTER_PIXEL_RGB565)return 0;
    pitch=b.pitch/2;
    pixels=(Color*)b.ptr;return 1;
}
int present(void){return aster_surface_present(surface);}
void destroy(void){if(surface)aster_surface_destroy(surface);surface=0;}
static inline Color *at(int x,int y){return pixels+(y+edge)*pitch+x+edge;}
static inline int inside(int x,int y){return (unsigned)(x+edge)<(unsigned)side&&(unsigned)(y+edge)<(unsigned)side;}
Color blend(Color a,Color b,int opacity){
    uint32_t aa=((uint32_t)a|(uint32_t)a<<16)&0x07e0f81f;
    uint32_t bb=((uint32_t)b|(uint32_t)b<<16)&0x07e0f81f;
    uint32_t mix=((aa*(32-opacity)+bb*opacity)>>5)&0x07e0f81f;
    return mix|(mix>>16);
}
static int curve(int r,int y){
    if(y<=0)return 0;
    int i=0;
    while((r-i)*(r-i)+y*y>r*r)++i;
    return i;
}
void box(int x,int y,int w,int h,int r,Color c){
    if(w<=0||h<=0)return;
    r=min2(r,min2(w,h)/2);
    for(int j=max2(0,-edge-y);j<min2(h,460+edge-y);++j){
        int cut=curve(r,r-min2(j,h-1-j));
        int a=max2(-edge,x+cut),b=min2(460+edge,x+w-cut);
        if(b<=a)continue;
        Color *p=at(a,y+j);
        for(int k=a;k<b;k++)*p++=c;
    }
}
void dot(int x,int y,int r,Color c){box(x-r,y-r,2*r+1,2*r+1,r,c);}
void stroke(int x,int y,int xx,int yy,int r,Color c){
    int steps=max2(1,max2(mag(xx-x),mag(yy-y)));
    for(int j=0;j<=steps;j+=max2(1,r/2))dot(x+(xx-x)*j/steps,y+(yy-y)*j/steps,r,c);
}
void star(int x,int y,int r,Color c){
    FOR(i,r){
        int w=max2(0,(r-i)*(r-i)/r);
        box(x-w,y-i,w*2+1,1,0,c);
        box(x-w,y+i,w*2+1,1,0,c);
    }
}
void art(int index){
    if(pageId!=index){
        if(readfile("/assets/res/pages.bin",page,sizeof(page),index*sizeof(page))!=sizeof(page)){
            box(-10,-10,480,480,0,INK);return;
        }
        pageId=index;
    }
    FOR(y,side)memcpy(pixels+y*pitch,page+(y+10-edge)*480+10-edge,side*2);
}
void shade(int y,int h,Color c,int opacity){
    for(int j=max2(-edge,y);j<min2(460+edge,y+h);j++){
        Color *p=at(-edge,j);
        FOR(i,side)p[i]=blend(p[i],c,opacity);
    }
}
void picture(int id,int x,int y,int size,int radius){
    const Color *p=(Color*)(atlas+6*3*(56*56+88*88))+id*126*126;
    FOR(j,size){
        int cut=curve(radius,radius-min2(j,size-1-j));
        const Color *row=p+j*126/size*126;
        for(int i=cut;i<size-cut;i++)if(inside(x+i,y+j))*at(x+i,y+j)=row[i*126/size];
    }
}
void sprite(int id,int x,int y,int size){
    int w=id<6?56:88,n=w*w;
    if(size<1)return;
    const Color *p=(Color*)(atlas+3*(id<6?id*n:6*56*56+(id-6)*n));
    const uint8_t *alpha=(const uint8_t*)(p+n);
    x-=size/2;y-=size/2;
    int lut[128];
    FOR(i,size)lut[i]=(i*w+w/2)/size;
    for(int j=max2(0,-edge-y);j<min2(460+edge-y,size);j++){
        int row=lut[j]*w;
        for(int i=max2(0,-edge-x);i<min2(460+edge-x,size);i++){
            int k=row+lut[i],a=alpha[k];
            if(id>=6)a=min2(255,max2(0,(a-160)*3));
            if(a){
                Color *dst=at(x+i,y+j);
                *dst=a>=250?p[k]:blend(*dst,p[k],(a+4)>>3);
            }
        }
    }
}
static const uint8_t *glyph(const char **s,int px){
    const uint8_t *u=(const uint8_t*)*s;
    uint32_t ch=*u++;
    if(ch>=0xc0){
        int n=ch>=240?3:ch>=224?2:1;
        ch&=(1<<(6-n))-1;
        while(n--&&*u)ch=(ch<<6)|(*u++&63);
    }
    *s=(const char*)u;
    uint32_t *codes=(uint32_t*)font+1;
    int lo=0,hi=glyphs;
    while(lo<hi){
        int m=(lo+hi)/2;
        if(codes[m]<ch)lo=m+1;else hi=m;
    }
    return letters[px==18?0:px==24?1:2][lo<(int)glyphs&&codes[lo]==ch?lo:0];
}
int width(int px,const char *s){
    int w=0;
    while(*s)w+=glyph(&s,px)[4];
    return w;
}
void txt(int x,int y,int px,Color c,const char *s){
    while(*s){
        const uint8_t *p=glyph(&s,px);
        int x0=x+(int8_t)p[2],y0=y+px*37/100+(int8_t)p[3],k=0;
        FOR(j,p[1])FOR(i,p[0]){
            int a=(p[5+k/2]>>(k%2?0:4))&15;
            if(a&&inside(x0+i,y0+j)){
                Color *d=at(x0+i,y0+j);
                *d=a==15?c:blend(*d,c,a*2+1);
            }
            k++;
        }
        x+=p[4];
    }
}
void mid(int x,int y,int px,Color c,const char *s){txt(x-width(px,s)/2,y,px,c,s);}
