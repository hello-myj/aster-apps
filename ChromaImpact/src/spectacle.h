// More than one actor can be caught in the foreground. The distant
// beams and falling petals use a separate, deterministic clock.
#pragma once
static void electric_dust(int x,int y,int t){
    for(int i=0;i<19;i++){
        int a=i*3+t/3, r=22+(i*17+(150-t)*3)%165;
        int u=x+r*cos32(a)/100,v=y+r*sin32(a)/130;
        if(v<65||v>344)continue;
        int b=a+2;
        seg(u,v,x+(r+25)*cos32(b)/100,y+(r+25)*sin32(b)/130,2,i&1?PINK:SKY);
        slash(u-3,v-2,5,4,2,i%3?IVORY:BLUE);
    }
}
static void event_horizon(int x,int y,int t){
    int r=clamp((t-15)*2,6,101);
    if(t>=103)r=max(5,101-(t-103)*96/39);
    int a=save.still?0:(t<100?t/2:50+t-100);
    if(r>11)ring(x,y,r+4,3,INDIGO);
    omen(0,x,y,2*r,sin32(a),cos32(a),0);
    if(t>31)electric_dust(x,y,t);
    for(int j=0;j<7;j++){
        int n=t/2+j*23,v=y+(r+10)*sin32(n)/100;
        if(v<61||v>351)continue;
        spark(x+(r+10)*cos32(n)/100,v,4+(j%4),j%2?PINK:IVORY);
    }
}
static void petals(int t,int age){
    for(int i=0;i<41;i++){
        int clock=t<135?t:age<0?135:135+age*4;
        int a=i*3+clock/3;
        int x=(31+i*97+clock*2+sin32(a)/6)%490-5;
        int y=59+(11+i*57+clock*(2+i%3)/2+cos32(a)/10)%279;
        int w=2+mag(sin32(a))/22;
        slash(x,y,w,4,i%2?4:-4,i%4?RGB(255,164,217):MAUVE);
        if(i%3==1)rect(x+1,y+1,2,1,IVORY);
    }
}
static int cut_y(int k,int x){
    static const int slant[]={-35,39,-6,-58,18,59,-27};
    int u=x-focus(),y=ground()-61-trace_height(k)/2;
    return clamp(y+slant[k]*u/100,67,347);
}
// Seven echoes of a single draw. The first one never appears until
// the scabbard has clicked shut and the brief silent beat has elapsed.
static void cut_ribbons(int t,int age){
    for(int k=0;k<CUTS;k++){
        int p=t-slash_tick[k];
        if(p< -4||age>19)continue;
        int finish=clamp((p+5)*51,0,480);
        int start=age>0?min(480,age*27):0;
        int side=k%2?-1:1;
        int w=p<6?max(1,7-mag(p)):age>=0?max(1,6-age/3):1;
        Ink glow=k%3==0?PINK:k%3==1?MAUVE:BLUE;
        int bend=k%2?1:-1;
        for(int n=start;n<finish;n++){
            int px=side>0?n:479-n,q=2*n-480;
            int rise=(230400-q*q)*bend*(k%3==2?26:10)/230400;
            int y=cut_y(k,px)+rise;
            if(p<9||age>=0){
                // Taper to a thin point at the head. Composite by column
                // so the next glint never cuts a gap in its predecessor.
                int half=1+w*min(40,min(finish-n,1+n))/52;
                rect(px,y-half-2,1,half*2+5,glow);
                rect(px,y-half+1,1,half*2-1,IVORY);
                if(p<4)rect(px,y+11*bend,1,2,MAUVE);
            }else if(p<20||n%20<16)rect(px,y,1,1,age< -7?MAUVE:IVORY);
        }
        if(p>=-3&&p<5){
            int u=side>0?finish:480-finish;
            int q=2*u-480;
            spark(u,cut_y(k,u)+(230400-q*q)*bend*(k%3==2?26:10)/230400,18,IVORY);
            streaks(focus(),cut_y(k,focus()),p,9,5,glow);
        }
    }
}
static void lunar_back(int t,int age){
    if(t<11)return;
    if(age<26){
        int r=clamp((t-10)*7,9,175);
        if(age>6)r=175-(age-6)*7;
        int split=age<0?0:min(34,age*3);
        omen(1,226,178,r,0,100,save.still?0:split);
    }
    petals(t,age);
    if(t>=DRAW_BEGIN&&t<DRAW_END+3){
        // Afterimages stay entirely behind the actor. No return dash.
        int px=sx(P.x);
        for(int j=3;j>=1;j--)
            sprite(170,max(sx(g.cut.origin+80),px-42*j),ground()-P.z,1,j==1?MAUVE:INDIGO);
    }
    if(t>132&&t<173){
        int r=2*(173-t);
        ring(focus(),ground()-76,r+3,1,MAUVE);
    }
}
static void shion_front(int t,int age){
    if(t>=31&&t<DRAW_BEGIN){
        int r=4+(t-30)/2;
        spark(sx(P.x)+8,ground()-36,r,MAUVE);
    }
    if(t<DRAW_BEGIN)return;
    if(t<DRAW_END+8){
        int end=min(sx(P.x)+55,457),start=max(22,46+(t-65)*36);
        int h=ground()-58;
        if(end>start){
            seg(start,h+7,end,h-7,2,MAUVE);
            seg(start,h+6,end,h-8,1,IVORY);
        }
    }
    // Follow the mouth of the scabbard. This spark does not touch the foe.
    if(t>=89&&t<DRAW_LOCK+6){
        int px=t<98?20:t<105?7:t<DRAW_LOCK?4:3;
        int r=t<DRAW_LOCK?4:19-3*(t-DRAW_LOCK);
        spark(sx(P.x)+px,ground()-62,r,t<DRAW_LOCK?MAUVE:IVORY);
    }
    if(t<slash_tick[0]-4)return;
    if(age>=0&&age<32)split_field(save.still?3:min(22,32-age),age);
    cut_ribbons(t,age);
    if(t>164)split_line(t-166);
    if(age>=0&&age<27){
        streaks(focus(),ground()-66,age,32,9,MAUVE);
        for(int j=0;j<24;j++){
            int pos=(j*83+age*7)%480;
            slash(pos,303-pos*106/480+age*(j%7-3),9,5,8,j%2?MAUVE:IVORY);
        }
    }
}
static void touchdown(int x,int y,int age,int w,Ink c){
    if(age<0||age>19)return;
    int r=age*3+w;
    for(int j=-3;j<=3;j++)rect(x-r+(r*j*j/14),y+j,2*r-r*j*j/7,1,j==0?IVORY:c);
    for(int i=0;i<5;i++){
        int k=i-2,dx=k*(w/3+age);
        int v=y-age*(19-age)*(2+i%3)/6;
        slash(x+dx,v,4+i%3,3,k,c);
    }
}
static void shower(int t,int y){
    for(int i=0;i<FANS;i++){
        const struct SkyDrop q=fan[i];
        int age=t-q.tick;
        if(age< -11||age>19)continue;
        Ink c=q.plane?PINK:BLUE;
        int v=y-(q.plane?51:3);
        if(age<0){
            int r=5-age*2;
            rect(q.x-r,v,2*r,3,c);
            for(int j=-1;j<=1;j+=2)rect(q.x+j*r,v-7,2,9,IVORY);
        }
        skyfall(q.x,v,age,q.width,c);
        touchdown(q.x,v,age,q.width,c);
    }
}
static void satellites(int t,int age){
    if(t<34||age>25)return;
    for(int i=0;i<3;i++){
        int a=t/3+i*11,h=i==1?0:15;
        int x=73+162*i+sin32(a)/4;
        int y=131+cos32(a)/9+h;
        int size=clamp((t-34-i*4)*5,0,43+i*4);
        if(age>4)size=max(0,size-(age-4)*3);
        if(size<3)continue;
        int tilt=sin32(a)/26;
        if(t>55&&age<0){
            int beat=(t+i*6)%22;
            if(beat<10){
                int u=clamp(x+sin32(a+5)*3/4,20,460);
                seg(x,y,u,y-83,3,BLUE);
                spark(x,y-18,6,IVORY);
            }
        }
        omen(3,x,y,size,sin32(tilt),cos32(tilt),0);
        if(t<55||age>=0)spark(x,y,5,IVORY);
    }
}
static void lock_on(int t,int age,int y){
    for(int i=0;i<g.count;i++)if(g.cut.mask>>i&1){
        int u=sx(g.cut.anchor[i]);
        for(int j=0;j<BEATS;j++){
            int delta=t-strike_tick[j];
            if(delta< -6||delta>11)continue;
            Ink c=j%2?PINK:BLUE;
            int near=u+((j*17)%35-17);
            skyfall(near,y-9,delta,13+(j%3)*3,c);
            touchdown(near,y-8,delta,14,c);
        }
        if(t>=166&&age<0){
            int r=clamp((182-t)*5,4,82);
            scope(u,y-52,r,t,IVORY);
            for(int k=-1;k<=1;k+=2)seg(u+k*r,y-17,u+k*2*r,65,2,GOLD);
        }
        if(age>=-6&&age<=9)skyfall(u,y-5,age,43,GOLD);
        touchdown(u,y-7,age,45,GOLD);
        streaks(u,y-58,age,18,6,GOLD);
    }
    if(age>=0&&age<26)ring(focus(),y-58,age*10+21,4,SKY);
}
