#include "studio.h"
#include "paint.h"

int playing=-1,deck,beat=-1,silent,writeError;
uint32_t elapsed,total;
static int poll,stepTime,fx[4],voice,solo;
static const char *slots[]={"/data/tide0.sav","/data/tide1.sav"};
static uint32_t check(const Profile *p){
    uint32_t h=2166136261u;
    const uint8_t *data=(const uint8_t*)p;
    for(uint32_t i=0;i<sizeof(*p);i++)if(i<8||i>=12)h=(h^data[i])*16777619u;
    return h;
}
void restore(void){
    user=(Profile){.magic=0x31444954,.melody={1,0,3,4,5,0,4,2},.tempo=1};
    FOR(s,2){
        Profile tmp;
        if(readfile(slots[s],&tmp,sizeof(tmp),0)==sizeof(tmp)&&tmp.magic==user.magic&&
           tmp.checksum==check(&tmp)&&tmp.serial>user.serial&&tmp.recent<LEVELS&&tmp.tempo<3)user=tmp;
    }
}
void save(void){
    uint32_t prev=user.serial;
    user.serial++;
    user.checksum=check(&user);
    const char *path=slots[user.serial&1];
    aster_handle_t f;
    int size=sizeof(user),done=0;
    if(aster_fs_open(path,strlen(path),ASTER_FS_O_WRONLY|ASTER_FS_O_CREAT|ASTER_FS_O_TRUNC,&f)>=0){
        while(done<size){
            int n=aster_fs_write(f,(const uint8_t*)&user+done,size-done);
            if(n<=0)break;
            done+=n;
        }
        if(aster_fs_close(f)<0)done=0;
    }
    writeError=done!=size;
    if(writeError)user.serial=prev;
}
void sound_init(void){
    aster_audio_info_t info={.size=sizeof(info),.version=1};
    if(aster_audio_get_info(&info,sizeof(info))<0){silent=1;return;}
    FOR(i,4){
        char path[36];aster_snprintf(path,sizeof(path),"/assets/res/fx%d.wav",i);
        fx[i]=aster_audio_effect_load(path,strlen(path));
    }
}
void sound_stop(void){
    if(playing>=0)aster_audio_stop();
    playing=-1;
    FOR(i,4){if(fx[i]>0)aster_audio_effect_unload(fx[i]);fx[i]=0;}
}
void cue(int i,int pitch){
    if(fx[i]<=0||(user.fxOff&&!solo))return;
    aster_audio_effect_play_desc_t d={.size=sizeof(d),.version=1,.pitch_q16=pitch,.gain_q16=i==3?49500:38300};
    aster_audio_effect_play_ex(fx[i],&d,sizeof(d));
}
void listen(int active){solo=active;}
void note(int n){
    const int key[]={65536,73562,82570,98193,110218,131072};
    voice^=1;cue(voice,key[n%6]);
}
void music(int i){
    if(user.musicOff&&!solo)i=-1;
    if(playing==i)return;
    elapsed=total=0;
    if(i<0)aster_audio_stop();
    else{
        char path[32];aster_snprintf(path,sizeof(path),"/assets/res/%d.mp3",i);
        if(aster_audio_start_file(path,strlen(path))<0){silent=1;i=-1;}
    }
    playing=i;poll=0;
}
void toggle_loop(void){
    if(beat>=0)beat=-1;
    else{beat=0;stepTime=0;if(user.melody[0])note(user.melody[0]-1);}
}
void clock_audio(int radio,int studio,int dt){
    if(studio&&beat>=0){
        const int length[]={417,313,250};
        stepTime+=dt;
        if(stepTime>=length[user.tempo]){
            stepTime-=length[user.tempo];
            beat=(beat+1)%8;
            if(user.melody[beat])note(user.melody[beat]-1);
        }
    }
    poll+=dt;
    if(playing<0||poll<240)return;
    poll=0;
    aster_audio_state_t s={.size=sizeof(s),.version=2};
    if(aster_audio_get_state(&s,sizeof(s))<0)return;
    elapsed=s.msec_done;total=s.msec_total;
    if(s.state==ASTER_AUDIO_IDLE){
        int next=playing;playing=-1;
        if(radio)next=deck=(deck+1)%(1+unlocked()/3);
        else if(next>=7)next=level/3+1;
        music(next);
    }
}
