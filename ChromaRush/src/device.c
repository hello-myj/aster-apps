#include "app.h"

Save save;
static aster_handle_t surface;
static uint32_t last;
static const char *slots[]={"/data/night-a.sav","/data/night-b.sav"};

static bool file_io(const char *path,int off,void *buf,int n,bool write){
    aster_handle_t f;
    int flags=write?ASTER_FS_O_WRONLY|ASTER_FS_O_CREAT|ASTER_FS_O_TRUNC:ASTER_FS_O_RDONLY;
    if(aster_fs_open(path,strlen(path),flags,&f)!=ASTER_OK)return false;
    bool ok=!off||aster_fs_seek(f,off,ASTER_FS_SEEK_SET)==ASTER_OK;
    while(ok&&n>0){
        int k=write?aster_fs_write(f,buf,n):aster_fs_read(f,buf,n);
        if(k<=0){ok=false;break;}
        n-=k;
        buf=(uint8_t *)buf+k;
    }
    return aster_fs_close(f)==ASTER_OK&&ok;
}
bool read_file(const char *path,int off,void *buf,int n){
    return file_io(path,off,buf,n,false);
}
static uint32_t checksum(const Save *s){
    uint32_t crc=~0u;
    for(unsigned i=0;i<offsetof(Save,crc);i++){
        crc^=((const uint8_t *)s)[i];
        for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
static void load(void){
    save=(Save){.magic=0x43520102};
    for(int i=0;i<2;i++){
        Save s;
        if(!read_file(slots[i],0,&s,sizeof s)||s.magic!=save.magic||s.crc!=checksum(&s))continue;
        if(s.serial>save.serial&&s.cleared>=0&&s.cleared<=6&&s.last>=0&&s.last<6&&
           s.active>=0&&s.active<=2&&s.run.d>=0&&s.run.d<6&&s.run.hero>=0&&
           s.run.hero<6&&s.run.room>=0&&s.run.room<5&&(unsigned)s.run.hard<=1)save=s;
    }
}
void store(void){
    ++save.serial;
    save.crc=checksum(&save);
    v.failed=!file_io(slots[save.serial&1],0,&save,sizeof save,true);
    if(v.failed)--save.serial; // Retry the same slot, keeping the last good one intact.
}
static const char *tracks[]={"title","hub","district1","district2","district3","district4",
                             "district5","boss","ending"};
static const char *sounds[]={"select","error","dash","pickup","break","hit","victory","defeat"};
static int bgm=-1,poll;
static int handles[8];
static void unload(int k){
    if(handles[k]>0)aster_audio_effect_unload(handles[k]);
    handles[k]=0;
}
static void cache(int k){
    if(handles[k]>0||save.quiet)return;
    char path[72];
    int len=aster_snprintf(path,sizeof path,"/assets/res/audio/sfx_%s.wav",sounds[k]);
    handles[k]=aster_audio_effect_load(path,len);
}
void music(int id){
    bool battle=v.scene==ARENA||v.scene==PAUSE||v.scene==QUIT||v.parent==PAUSE||v.parent==ARENA;
    int first=battle?DASH:SELECT;
    for(int i=0;i<8;i++)if(save.quiet||(battle?(i<DASH||i>HIT):(i>=DASH&&i<=HIT)))unload(i);
    cache(first);cache(first+1);
    if(battle){cache(BREAK);cache(HIT);}
    if(save.mute)id=-1;
    if(id==bgm)return;
    if(bgm>=0)aster_audio_stop();
    bgm=-1;
    if(id<0)return;
    char path[72];
    int n=aster_snprintf(path,sizeof path,"/assets/res/audio/%s.mp3",tracks[id]);
    if(aster_audio_start_file(path,n)==ASTER_OK)bgm=id;
    poll=750;
}
void cue(int id,int pitch){
    if(save.quiet)return;
    cache(id);
    if(handles[id]<=0)return;
    aster_audio_effect_play_desc_t d={.size=sizeof d,.version=1,.pitch_q16=pitch,
        .gain_q16=id==PICKUP?13900:id==BREAK?25200:31500};
    aster_audio_effect_play_ex(handles[id],&d,sizeof d);
}
static void frame(void){
    uint32_t now=aster_time_now_ms();
    int dt=min(75,(int)(now-last));
    last=now;
    update(dt);
    if(bgm>=0&&(poll-=dt)<=0){
        poll=500;
        aster_audio_state_t s={.size=sizeof s,.version=2};
        if(!aster_audio_get_state(&s,sizeof s)&&s.state==ASTER_AUDIO_IDLE){
            int t=bgm;bgm=-1;music(t);
        }
    }
    if(!v.dirty)return;
    aster_surface_buffer_t b={.size=sizeof b,.version=1};
    if(aster_surface_acquire(surface,&b,sizeof b)!=ASTER_OK||!b.ptr)return;
    render(b.ptr,b.pitch/2);
    v.dirty=aster_surface_present(surface)!=ASTER_OK;
}

ASTER_APP_EXPORT int aster_app_init(void){
    aster_display_info_t info={.size=sizeof info,.version=1};
    if(aster_display_get_info(0,&info,sizeof info)<0||info.app_width!=480||info.app_height!=480)return -3;
    aster_surface_desc_t desc={.size=sizeof desc,.version=1,.width=480,.height=480,.format=ASTER_PIXEL_RGB565};
    if(aster_surface_create(&desc,sizeof desc,&surface)<0)return -2;
    load();
    if(!init_graphics()){aster_surface_destroy(surface);surface=0;return -7;}
    v.d=min(5,save.cleared);
    v.hero=save.last;
    show(TITLE);
    last=aster_time_now_ms();
    aster_printf("Chroma Rush 480x480  /  %d districts cleared\n",save.cleared);
    return aster_app_set_framerate(30);
}
ASTER_APP_EXPORT void aster_app_event(const aster_event_t *e){
    if(e->type==ASTER_EVENT_FRAME)frame();
    if(e->type==ASTER_EVENT_TOUCH&&!e->u.touch.slot)
        touch(e->u.touch.action,(Point){clamp(e->u.touch.x,0,479),clamp(e->u.touch.y,0,479)});
    if(e->type==ASTER_EVENT_KEY&&e->u.key.pressed&&e->u.key.code==1)back();
}
ASTER_APP_EXPORT void aster_app_pause(void){
    if(v.scene==ARENA&&!v.phase)show(PAUSE);
    if(bgm>=0)aster_audio_pause();
}
ASTER_APP_EXPORT void aster_app_resume(void){
    if(bgm>=0)aster_audio_resume();
    v.dirty=true;last=aster_time_now_ms();
}
static void release(void){
    if(bgm>=0){aster_audio_stop();bgm=-1;}
    for(int i=0;i<8;i++)unload(i);
    if(surface){aster_surface_destroy(surface);surface=0;}
}
ASTER_APP_EXPORT void aster_app_stop(void){release();}
ASTER_APP_EXPORT void aster_app_destroy(void){release();}
