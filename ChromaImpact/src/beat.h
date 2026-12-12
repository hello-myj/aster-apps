// A short optional cabinet game inside the second stop of each district.
// One note per two beats of the 136 BPM surge track; 8 notes per phrase.
#pragma once
static const char phrase[6][9]={"JJDKJDKJ","KJKDJJDK","DDKJKKDJ","JKDKJDDJ","DJKDKJDJ","KDJJDKJK"};
static int hit_at(int i){return (i+2)*120000/136;}
static int beat_key(int i){
    char c=phrase[R.d][i];
    return c=='D'?DODGE:c=='K'?JUMP:ATTACK;
}
void beat_start(void){
    clear_keys();
    g.rhythm=1;g.hits=g.beatFlash=g.beatIndex=0;
    music(11);
}
void beat_step(void){
    if(g.rhythm<0){
        if(++g.rhythm==0){clear_keys();music(theme());}
        return;
    }
    g.rhythm+=16;
    g.beatFlash-=sign(g.beatFlash);
    if(g.beatIndex>=8){
        if(g.rhythm<hit_at(7)+450)return;
        if(g.hits>=6){
            R.rest=1;g.meter=min(MAX_METER,g.meter+100);g.score+=150*g.hits;
            cue(CACHE_FX,73800);save_walk();
        }else cue(GUARD_FX,49000);
        g.rhythm=-106;clear_keys();return;
    }
    int gap=hit_at(g.beatIndex)-g.rhythm;
    int input=g.press&((1<<DODGE)|(1<<ATTACK)|(1<<JUMP));
    if(gap< -180||(input&&gap<=180)){
        int k=beat_key(g.beatIndex);
        if(gap>=-180&&input==(1<<k)){
            g.hits++;g.beatFlash=22;
            cue(k==ATTACK?JAB_FX:k==JUMP?BOOT_FX:SLIP_FX,65536+1500*g.beatIndex);
        }else{
            g.beatFlash=-22;cue(GUARD_FX,48100);
        }
        g.beatIndex++;
    }
}
#ifndef IMPACT_LOGIC_ONLY
void machine_draw(void){
    int x=266-g.cam,y=FLOOR;
    if(x< -50)return;
    Ink c=R.rest?GRAY:PINK;
    rect(x-39,y-121,78,122,BLACK);
    rect(x-34,y-119,68,22,c);
    mid(x,y-115,1,BLACK,"节奏街机");
    rect(x-30,y-91,60,43,DEEP);
    for(int j=0;j<7;j++){
        int h=R.rest?3:6+mag((g.step+5*j)%43-21);
        rect(x-25+8*j,y-54-h,5,h,dye[j%3]);
    }
    rect(x-41,y-46,82,10,c);
    ball(x-20,y-49,5,RED);rect(x+9,y-49,13,4,GOLD);
    rect(x-5,y-27,10,15,DIM);rect(x-2,y-23,4,6,IVORY);
    if(!R.rest){slash(x-41,y-154,76,25,7,BLACK);mid(x,y-147,1,GOLD,"节拍挑战");}
}
void beat_draw(void){
    rect(0,58,480,290,BLACK);
    dots(0,60,480,72,DEEP);
    logo(240,79,3,IVORY,"节拍挑战");
    if(g.rhythm<0){
        char s[32];aster_snprintf(s,sizeof s,"%d / 8",g.hits);
        mid(240,166,4,g.hits>=6?GOLD:GRAY,s);
        mid(240,263,2,IVORY,g.hits>=6?"能量 +100":"再试一次吧");return;
    }
    mid(240,137,1,IVORY,"音符抵达白框时按对应按键，命中六次获得 100 能量");
    rect(0,181,480,76,DEEP);
    rect(68,176,68,86,IVORY);rect(72,180,60,78,BLACK);
    for(int i=g.beatIndex;i<8;i++){
        int x=102+(hit_at(i)-g.rhythm)*184/1000;
        if(x>506)break;
        int k=beat_key(i);
        ball(x,219,25,k==DODGE?BLUE:k==JUMP?GOLD:PINK);
        mid(x,207,2,BLACK,k==DODGE?"闪":k==JUMP?"跳":"击");
    }
    for(int i=0;i<8;i++)rect(101+35*i,288,30,7,i<g.hits?MINT:DIM);
    if(g.beatFlash)mid(240,306,2,g.beatFlash>0?MINT:RED,g.beatFlash>0?"命中":"错过");
    else mid(240,311,1,GRAY,"闪 K     跳 SPACE     击 J");
}
#endif
