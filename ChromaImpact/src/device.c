#include "app.h"

Save save;
static aster_handle_t surface;
static uint32_t last;
static unsigned sfx_plays,sfx_errors;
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
static uint32_t checksum(const void *s,unsigned bytes){
    uint32_t crc=~0u;
    for(unsigned i=0;i<bytes;i++){
        crc^=((const uint8_t *)s)[i];
        for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
// Earlier saves ended at Run.hurt (1.0.1) or choice (1.1.0 and 1.1.1).
// Check the original CRC before copying the prefix. Leave both slots alone
// on read so that a user can safely test a build before saving.
enum { SAVE_MAGIC=0x43520107, PREVIOUS=offsetof(Save,run)+offsetof(Run,favor) };
static bool read_slot(int i,Save *s,bool *legacy){
    uint32_t magic=0;
    if(!read_file(slots[i],0,&magic,4))return false;
    unsigned bytes;
    switch(magic){
    case 0x43520102:bytes=offsetof(Save,run)+offsetof(Run,fighter);break;
    case 0x43520103:bytes=PREVIOUS+8;break;
    case 0x43520104:bytes=PREVIOUS+12;break;
    case 0x43520105:bytes=offsetof(Save,trials)-4;break;
    case 0x43520106:bytes=offsetof(Save,crc)-4;break;
    case SAVE_MAGIC:bytes=offsetof(Save,crc);break;
    default:return false;
    }
    uint32_t record[sizeof(Save)/4];
    if(!read_file(slots[i],0,record,bytes+4)||record[0]!=magic||
       checksum(record,bytes)!=record[bytes/4])return false;
    *legacy=magic!=SAVE_MAGIC;
    *s=(Save){0};
    if(*legacy&&magic<0x43520105){
        memcpy(s,record,min(PREVIOUS,(int)bytes));
        if(bytes>PREVIOUS)memcpy(&s->album,(const uint8_t *)record+PREVIOUS,bytes-PREVIOUS);
        s->run.leg=s->run.room==2?5:s->run.room==1?2:0;
        if(s->run.room==ROAD){s->run.where=70;s->run.notes=s->run.spoken=0;}
        s->run.coins=2;
    }else if(*legacy){
        // v1.4 inserts one word after Run, retaining the previous metadata tail.
        const size_t pos=offsetof(Save,roster);
        memcpy(s,record,pos);
        memcpy(&s->pace,(const uint8_t *)record+pos,bytes-pos);
        if(magic==0x43520106){
            for(int d=0;d<4;d++)if(((s->trials>>(d*3))&7)==7)s->roster|=1u<<d;
        }
    }else memcpy(s,record,bytes);
    if(*legacy){
        // Carry over all records. The new edition has its own recruit board.
        // Keep the existing fighter for the remainder of an active chapter.
        if(magic==0x43520105&&s->pace==1)s->pace=0;
        if(!s->active&&magic<0x43520106)s->choice=REI;
        if(magic==0x43520106){
            if(s->active)s->choice=s->run.fighter;
            else if(s->choice>REI&&s->choice<CREW_COUNT&&!(s->roster&(1u<<(s->choice-1))))s->choice=REI;
        }
    }
    s->magic=SAVE_MAGIC;
    int phase=s->run.phase;
    if(phase&&phase!=DRAFT&&phase!=SHOP&&phase!=FORK&&(phase<100||phase>105))return false;
    return s->roster<16&&(unsigned)s->run.meter<=MAX_METER&&(unsigned)s->pace<3&&(unsigned)s->vocals<=1&&(unsigned)s->run.leg<6&&(unsigned)s->run.path<2;
}
static void load(void){
    save=(Save){.magic=SAVE_MAGIC};
    for(int i=0;i<2;i++){
        Save s;
        bool legacy=false;
        if(!read_slot(i,&s,&legacy))continue;
        if(s.serial>save.serial&&s.cleared>=0&&s.cleared<=6&&s.active<=1&&
           s.active>=0&&s.run.d>=0&&s.run.d<6&&s.run.mod>=0&&s.run.mod<=5&&
           (unsigned)s.choice<CREW_COUNT&&(unsigned)s.run.fighter<CREW_COUNT&&
           s.run.mode>=0&&s.run.mode<3&&s.run.room>=0&&s.run.room<=ROAD&&(unsigned)s.run.hard<=1){
            save=s;
            v.upgraded=legacy;
        }
    }
}
void store(void){
    ++save.serial;
    save.crc=checksum(&save,offsetof(Save,crc));
    v.failed=!file_io(slots[save.serial&1],0,&save,sizeof save,true);
    if(v.failed)--save.serial; // Retry the same slot, keeping the last good one intact.
}
#include "sound.h"
// IDs are shared with the radio. Append new MP3 stems after the existing tracks.
static const char *const tracks[]={
    "title","hub","district1","district2","district3","district4","district5","boss","ending",
    "walk","den","surge","nemesis","sunrise","arrival","neon","train","tower","dawn",
    "boss1","boss2","boss3","boss4","boss5","boss6","district6","trials"
};
static const char *const menu_files[CUE_COUNT]={
    [SELECT]="sfx_select",[ERROR_TONE]="sfx_error",[WIN]="sfx_victory",[LOSE]="sfx_defeat"
};
enum { VOICES=4 };
typedef struct { int handle,id; uint32_t until; } Voice;
static Voice voices[VOICES];
static uint32_t bank[SOUND_BANK_BYTES/4];
static bool bank_loaded,battle_audio;
static int bgm=-1,poll;
static void unload(int slot){
    Voice *q=&voices[slot];
    if(q->handle>0)aster_audio_effect_unload(q->handle);
    *q=(Voice){0};
}
static void prepare_audio(void){
    // One contiguous read at startup. All fight cues thereafter use RAM,
    // including after leaving the pause menu or changing the BGM.
    if(!bank_loaded&&v.scene!=ARENA){
        bank_loaded=read_file("/assets/res/sound.bin",0,bank,sizeof bank)&&bank[0]==SOUND_BANK_TAG;
        if(!bank_loaded)aster_printf("impact sound bank missing or mismatched\n");
    }
}
static Voice *cache(int id,uint32_t now){
    const SoundClip *clip=&clips[id];
    int slot=0,best=0x7fffffff;
    // Keep ringing impacts when possible. Prefer idle slots, then the
    // shortest remaining tail. Quiet footsteps may never cut off a hit.
    for(int i=0;i<VOICES;i++){
        Voice *q=&voices[i];
        // Let the next slash overlap the previous tail if another channel
        // is free, but keep the voice limit and never steal a vocal attack.
        if(q->handle&&q->id==id&&
           ((id!=EDGE1_FX&&id!=EDGE2_FX&&id!=THUNDER_FX)||(int32_t)(q->until-now)<=0))return q;
        int remaining=q->handle?(int32_t)(q->until-now):-0x7fffffff;
        if(remaining<best){best=remaining;slot=i;}
    }
    if(best>0&&id==STEP_FX)return NULL;
    unload(slot);
    int h=0;
    if(clip->size&&bank_loaded){
        h=aster_audio_effect_load_memory((const uint8_t *)bank+clip->offset,clip->size);
    }else if(menu_files[id]&&v.scene!=ARENA){
        char path[72];
        int len=aster_snprintf(path,sizeof path,"/assets/res/audio/%s.wav",menu_files[id]);
        h=aster_audio_effect_load(path,len);
    }
    if(h<=0){++sfx_errors;return NULL;}
    voices[slot]=(Voice){h,id,now};
    return &voices[slot];
}
void music(int id){
    prepare_audio();
    bool battle=v.scene==ARENA||v.scene==PAUSE||v.parent==PAUSE||v.parent==ARENA;
    if(save.quiet&MUTE_FX){
        for(int i=0;i<VOICES;i++)unload(i);
    }else if(battle&&!battle_audio){
        uint32_t now=aster_time_now_ms();
        for(int i=0;i<VOICES;i++)unload(i);
        cache(RUSH,now);cache(JAB_FX,now);cache(STRIKE,now);cache(CRUSH,now);
    }else if(!battle&&v.scene==TITLE){
        cache(SELECT,aster_time_now_ms());
    }
    battle_audio=battle&&!(save.quiet&MUTE_FX);
    if((v.scene==RADIO?v.radioMute:save.mute)||(unsigned)id>=sizeof tracks/sizeof tracks[0])id=-1;
    if(id==bgm)return;
    if(bgm>=0)aster_audio_stop();
    bgm=-1;v.banner=0;v.nowPlaying=-1;v.playback=0;
    if(id<0)return;
    char path[72];
    int n=aster_snprintf(path,sizeof path,"/assets/res/audio/%s.mp3",tracks[id]);
    int rc=aster_audio_start_file(path,n);
    if(rc==ASTER_OK){
        bgm=id;v.nowPlaying=id;v.playback=0;
        v.banner=vocal_track(id)?4200:0;
    }
    else aster_printf("impact music=%d error=%d\n",id,rc);
    poll=750;
}
void cue(int id,int pitch){
    if((unsigned)id>=CUE_COUNT)return;
    if(save.quiet&(id>=REI_HOLD?MUTE_ACTORS:MUTE_FX))return;
    if(v.scene==ARENA&&menu_files[id]){
        id=id==SELECT?TALK_FX:id==ERROR_TONE?GUARD_FX:id==WIN?CACHE_FX:BRUISE_FX;
    }
    uint32_t now=aster_time_now_ms();
    Voice *q=cache(id,now);
    if(!q)return;
    pitch=clamp(pitch,32768,131072);
    const SoundClip *clip=&clips[id];
    aster_audio_effect_play_desc_t d={.size=sizeof d,.version=1,.pitch_q16=pitch,
        .gain_q16=clip->size?clip->gain:31000};
    if(aster_audio_effect_play_ex(q->handle,&d,sizeof d)==ASTER_OK){
        uint32_t ms=clip->size?clip->ms:(id==WIN||id==LOSE?1060:200);
        q->until=now+(ms*65536u)/pitch;
        ++sfx_plays;
    }else ++sfx_errors;
}
// Use elapsed wall time, not the game's fixed step. Only count battle frames.
static void timing(uint32_t start,uint32_t drawn,uint32_t sent,bool ok){
    static uint32_t since,frames,draw,present,failed;
    static int mode=-1,room=-1;
    if(v.scene!=ARENA||mode!=showcase||room!=R.room||start-since>4000){
        mode=v.scene==ARENA?showcase:-1;
        room=R.room;
        since=start;frames=draw=present=failed=0;
    }
    if(v.scene!=ARENA)return;
    if(ok)++frames;else ++failed;
    draw+=drawn-start;present+=sent-drawn;
    unsigned elapsed=sent-since,count=frames+failed;
    if(elapsed>=3000){
        aster_printf("impact mode=%d zone=%d wave=%d ms=%u frames=%u fail=%u fps10=%u draw10=%u present10=%u hit=%d audio=%u/%u\n",
                     mode,R.d+1,room+1,elapsed,frames,failed,frames*10000/elapsed,
                     draw*10/count,present*10/count,g.total,sfx_plays,sfx_errors);
        if(showcase)aster_printf("stride poses=%u\n",g.runFrames);
        since=sent;frames=draw=present=failed=0;
    }
}
static void frame(void){
    uint32_t now=aster_time_now_ms();
    int dt=min(75,(int)(now-last));
    last=now;
    update(dt);
    if(bgm>=0&&(poll-=dt)<=0){
        poll=125;
        aster_audio_state_t s={.size=sizeof s,.version=2};
        int rc=aster_audio_get_state(&s,sizeof s);
        if(!rc&&s.state==ASTER_AUDIO_PLAYING){
            if(v.playback/100!=(int)s.msec_done/100&&(v.scene==RADIO||v.scene==ENDING))v.dirty=true;
            v.playback=s.msec_done;
        }
        if(!rc&&s.state==ASTER_AUDIO_IDLE){
            int t=bgm;
            if(v.scene!=RADIO){
                if(t==13)t=8;
                else if(t==14)t=1;
            }
            bgm=-1;
            music(t);
        }
    }
    if(!v.dirty)return;
    aster_surface_buffer_t b={.size=sizeof b,.version=1};
    if(aster_surface_acquire(surface,&b,sizeof b)!=ASTER_OK||!b.ptr)return;
    uint32_t start=aster_time_now_ms();
    render(b.ptr,b.pitch/2);
    uint32_t drawn=aster_time_now_ms();
    v.dirty=aster_surface_present(surface)!=ASTER_OK;
    timing(start,drawn,aster_time_now_ms(),!v.dirty);
}

ASTER_APP_EXPORT int aster_app_init(void){
    aster_display_info_t info={.size=sizeof info,.version=1};
    if(aster_display_get_info(0,&info,sizeof info)<0||info.app_width!=480||info.app_height!=480)return -3;
    aster_surface_desc_t desc={.size=sizeof desc,.version=1,.width=480,.height=480,.format=ASTER_PIXEL_RGB565};
    if(aster_surface_create(&desc,sizeof desc,&surface)<0)return -2;
    load();
    if(!init_graphics()){aster_surface_destroy(surface);surface=0;return -7;}
    v.d=min(5,save.cleared);
    show(TITLE);
    last=aster_time_now_ms();
    aster_printf("Chroma Impact 480x480  /  %d districts cleared\n",save.cleared);
    return aster_app_set_framerate(30);
}
ASTER_APP_EXPORT void aster_app_event(const aster_event_t *e){
    if(showcase&&(e->type==ASTER_EVENT_TOUCH||e->type==ASTER_EVENT_KEY)){
        leave_showcase();return;
    }
    if(e->type==ASTER_EVENT_FRAME)frame();
    if(e->type==ASTER_EVENT_TOUCH&&e->u.touch.slot<TOUCH_SLOTS)
        touch(e->u.touch.slot,e->u.touch.action,(Point){clamp(e->u.touch.x,0,479),clamp(e->u.touch.y,0,479)});
    if(e->type==ASTER_EVENT_KEY)key(e->u.key.code,e->u.key.pressed);
}
ASTER_APP_EXPORT void aster_app_pause(void){
    leave_showcase();
    clear_keys();
    if(v.scene==ARENA)show(PAUSE);
    if(bgm>=0)aster_audio_pause();
}
ASTER_APP_EXPORT void aster_app_resume(void){
    if(bgm>=0)aster_audio_resume();
    v.dirty=true;last=aster_time_now_ms();
}
static void release(void){
    if(bgm>=0){aster_audio_stop();bgm=-1;}
    for(int i=0;i<VOICES;i++)unload(i);
    if(surface){aster_surface_destroy(surface);surface=0;}
}
ASTER_APP_EXPORT void aster_app_stop(void){release();}
ASTER_APP_EXPORT void aster_app_destroy(void){release();}
