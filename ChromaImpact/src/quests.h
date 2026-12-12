// Only included by walk.c. Stage checks and input stay identical in the
// fixed-tick controller, the simulator and the P4 build.
#pragma once

// Save the current puzzle and completed stages in the run. Position, timers,
// crane motion, the currently passing train and the twin are volatile.
#define QDATA (R.quest)
#define LIVE (g.questLive)
enum { Q_INTRO, Q_FIRST, Q_SECOND, Q_THIRD, Q_TURN_IN, Q_AGAIN, Q_REMINDER };

static int quest_index(void){
    for(int i=0;i<3;i++)if(!(R.notes&(1<<i)))return i;
    return 3;
}
static int spot(int i){return 440+306*i;}
static int npc_x(void){return R.notes==7&&R.spoken?1225:208;}
static int quest_local(void){
    if(mag(P.x-npc_x())<72)return 2;
    int i=quest_index();
    if(R.spoken&&i<3&&mag(P.x-spot(i))<74)return 4+i;
    return 0;
}
static int quest_pressed(int key){return (g.press>>key)&1;}
static int quest_held(int key){return ((g.buttons|g.press)>>key)&1;}
static int quest_axis(void){return quest_held(RIGHT)-quest_held(LEFT);}
static int quest_wave(int t,int half){
    int u=t%(4*half);
    return u<2*half?u-half:3*half-u;
}

static void q_clear(void){
    for(int i=0;i<14;i++)LIVE[i]=0;
    clear_keys();
    P.act=IDLE;P.time=P.z=P.vz=P.jumped=P.rushcd=0;
}
static void q_dialogue(int id){
    q_clear();
    LIVE[13]=id;
    g.talk=1;
    cue(TALK_FX,61000+id*3500);
}
static void q_converse(void){
    if(!g.talk){
        q_dialogue(R.favor?Q_AGAIN:!R.spoken?Q_INTRO:
                   R.notes==7?Q_TURN_IN:Q_REMINDER);
        return;
    }
    int id=LIVE[13];
    clear_keys();
    if(++g.talk<=(id==Q_INTRO?3:2)){
        cue(TALK_FX,66300+g.talk*4000);
        return;
    }
    g.talk=0;
    if(id==Q_INTRO){
        R.spoken=1;
        save_walk();
    }
    if(id==Q_TURN_IN&&!R.favor){
        R.favor=1;
        save.album|=1<<R.d;
        P.hp=min(120,P.hp+30);
        g.meter=min(MAX_METER,g.meter+30);
        g.score+=1000;
        g.tag=180;g.notice=3;
        cue(CACHE_FX,88000);
        save_walk();
    }
}
static void q_success(void){
    int k=LIVE[0]-1;
    R.notes|=1<<k;
    g.meter=min(MAX_METER,g.meter+12);
    g.score+=250;
    QDATA[0]=0;
    g.burstTime=25;
    cue(CACHE_FX,62000+10000*k);
    save_walk();
    q_dialogue(k+Q_FIRST);
}
static void q_error(void){
    LIVE[12]=45;cue(GUARD_FX,48400);
}

// The shop brand has a different wiring diagram on every awning. Current
// always flows to the right so the player can solve from left to right.
static int lights_mask(int k,int i){
    int bits=1<<i;
    if(i+1<3+k)bits|=1<<(i+1);
    if(k==1&&i==0)bits|=1<<2;
    if(k==2&&i==1)bits|=1<<4;
    return bits;
}
static int light_goal(int k,int i){
    static const char *const goals[]={"012","2012","12021"};
    return goals[k][i]-'0';
}
static void change_light(int k,int i,int step){
    int mask=lights_mask(k,i);
    for(int j=0;j<3+k;j++)if(mask&(1<<j))QDATA[1+j]=(QDATA[1+j]+step+3)%3;
}

// Four ports clockwise from north. Water can only enter a tile if its inlet
// actually meets its neighbour's outlet.
static int turn_pipe(int p,int cw){
    return cw?((p<<1)|(p>>3))&15:((p>>1)|(p<<3))&15;
}
static int pipe_flow(int k){
    int inlet=k==1?3:0;
    int fed=(QDATA[inlet+1]&8)?1<<inlet:0;
    for(int j=0;j<9;j++){
        int prev=fed;
        for(int i=0;i<9;i++)if(fed&(1<<i)){
            int p=QDATA[1+i];
            if(i>2&&(p&1)&&(QDATA[i-2]&4))fed|=1<<(i-3);
            if(i%3<2&&(p&2)&&(QDATA[i+2]&8))fed|=1<<(i+1);
            if(i<6&&(p&4)&&(QDATA[i+4]&1))fed|=1<<(i+3);
            if(i%3&&(p&8)&&(QDATA[i]&2))fed|=1<<(i-1);
        }
        if(fed==prev)break;
    }
    return fed;
}
static void next_train(int k){
    static const char *const platform[]={"012","1202","20121"};
    LIVE[2]=26;LIVE[5]=platform[k][QDATA[1]]-'0';LIVE[6]=-1;
    LIVE[7]=0;
}

static void q_begin(void){
    int k=quest_index();
    if(k>=3||!R.spoken)return;
    q_clear();
    LIVE[0]=k+1;
    // Reopening the same cabinet retains every rotated tile and examination.
    if(QDATA[0]!=k+1){
        for(int i=0;i<12;i++)QDATA[i]=0;
        QDATA[0]=k+1;
        if(R.d==1){
            static const char *const scramble[]={"121","2112","11221"};
            for(int i=0;i<3+k;i++)QDATA[i+1]=light_goal(k,i);
            for(int i=0;i<3+k;i++)change_light(k,i,'0'-scramble[k][i]);
        }else if(R.d==3){
            static const uint8_t layout[3][9]={
                {10,12,0,0,3,12,0,0,3},
                {6,12,0,9,5,6,0,3,9},
                {10,10,12,6,10,9,3,10,10}
            };
            static const char *const twist[]={"120010002","210102021","113212121"};
            for(int i=0;i<9;i++){
                int piece=layout[k][i];
                for(int j='0';j<twist[k][i];j++)piece=turn_pipe(piece,0);
                QDATA[i+1]=piece;
            }
        }
    }
    if(R.d==0){
        LIVE[2]=LIVE[6]=240;LIVE[7]=k==1?361:110;
    }else if(R.d==2){
        QDATA[1]=clamp(QDATA[1],0,2+k);
        next_train(k);
    }else if(R.d==3)LIVE[6]=pipe_flow(k);
    else if(R.d==5){
        LIVE[2]=84;LIVE[3]=396;
        LIVE[6]=((int[]){300,130,328})[k];
        LIVE[7]=((int[]){100,266,245})[k];
        LIVE[10]=472;
    }
    cue(TALK_FX,79900);
}

// Align a swinging hook with the moving hold, then lower onto the receiving
// barge. Damping trades travel speed for accuracy. The two moves are separate.
static void crane_step(int k){
    if(LIVE[8]){
        if(!--LIVE[8]){
            if(LIVE[3]){q_success();return;}
            LIVE[3]=1;
            cue(SNAP_FX,69200);
        }
        return;
    }
    int damp=quest_held(JUMP);
    LIVE[2]=clamp(LIVE[2]+quest_axis()*(damp?2:4),55,425);
    int t=LIVE[1];
    int sway=quest_wave(t*(3+k),92);
    LIVE[6]=LIVE[2]+sway*(damp?4:19+5*k)/92;
    int base=LIVE[3]?(k==1?108:356):(k==1?361:110);
    LIVE[7]=base+quest_wave(t*(k+1)+83*LIVE[3],100)*(11+12*k)/100;
    if(quest_pressed(ATTACK)){
        if(mag(LIVE[6]-LIVE[7])<=22){
            LIVE[8]=72;
            cue(CRUSH,51000);
        }else q_error();
    }
}
static void puzzle_step(int k){
    int n=R.d==1?3+k:R.d==3?9:4;
    int dir=quest_pressed(RIGHT)-quest_pressed(LEFT);
    int *cursor=QDATA+10;
    if(dir){
        *cursor=(*cursor+dir+n)%n;
        cue(STEP_FX,83200);
    }
    int i=*cursor;
    int action=quest_pressed(ATTACK),alt=quest_pressed(JUMP);
    if(!action&&!alt)return;
    if(R.d==1){
        change_light(k,i,action?1:-1);
        cue(JAB_FX,68000+i*5000);
        for(int j=0;j<n;j++)if(QDATA[1+j]!=light_goal(k,j))return;
        q_success();
    }else if(R.d==3){
        if(!QDATA[1+i]){q_error();return;}
        QDATA[1+i]=turn_pipe(QDATA[1+i],action);
        LIVE[6]=pipe_flow(k);
        cue(SNAP_FX,55000+i*3000);
        int goal=k==1?5:8;
        if((LIVE[6]&(1<<goal))&&(QDATA[1+goal]&2))q_success();
    }else{
        // Suspect files can be pinned during comparison; a failed submission
        // marks just that file, leaving other evidence and the clock intact.
        if(alt){QDATA[2]^=1<<i;cue(SNAP_FX,64400);return;}
        if(i==((int[]){2,0,3})[k])q_success();
        else {QDATA[1]|=1<<i;q_error();}
    }
}

static void train_step(int k){
    if(quest_pressed(LEFT)){LIVE[3]^=1;cue(SNAP_FX,60000);}
    if(quest_pressed(RIGHT)){LIVE[4]^=1;cue(SNAP_FX,77400);}
    if(LIVE[8]){--LIVE[8];return;}
    int old=LIVE[2];
    LIVE[7]+=quest_held(JUMP)?3:9+2*k;
    int x=LIVE[2]=26+LIVE[7]/4;
    if(old<155&&x>=155)LIVE[6]=LIVE[3]?3:0;
    if(old<282&&x>=282&&LIVE[6]==3)LIVE[6]=LIVE[4]?2:1;
    if(x<419)return;
    bool ok=LIVE[5]==LIVE[6];
    if(ok){
        if(++QDATA[1]>=3+k){q_success();return;}
        cue(CACHE_FX,62000+5500*QDATA[1]);
    }else q_error();
    next_train(k);LIVE[8]=34;
}

static void mirror_step(int k){
    LIVE[2]=clamp(LIVE[2]+3*quest_axis(),50,430);
    if(!LIVE[4])LIVE[3]=480-LIVE[2];
    if(quest_pressed(ATTACK)){
        if(LIVE[4]){LIVE[4]=0;LIVE[3]=480-LIVE[2];LIVE[8]=0;}
        else if(mag(LIVE[3]-LIVE[6])<=22){LIVE[4]=1;cue(SHATTER,71100);}
        else q_error();
    }
    if(quest_pressed(JUMP)&&!LIVE[5]){LIVE[9]=13;cue(RUSH,97000);}
    if(LIVE[5]||LIVE[9])LIVE[5]=max(0,LIVE[5]+LIVE[9]--);
    if(!LIVE[5])LIVE[9]=0;
    if(k){
        LIVE[10]-=2+k;
        if(LIVE[10]<0)LIVE[10]=540;
        if(!LIVE[11]&&mag(LIVE[10]-LIVE[2])<12&&LIVE[5]<18){
            LIVE[11]=36;
            LIVE[8]=max(0,LIVE[8]-32);
            q_error();
        }
    }
    LIVE[11]=dec(LIVE[11]);
    if(LIVE[4]&&mag(LIVE[2]-LIVE[7])<=22){
        if(!LIVE[11]&&++LIVE[8]>=100+k*20)q_success();
    }else LIVE[8]=0;
}

static void quest_tick(void){
    int k=LIVE[0]-1;
    if(quest_pressed(DODGE)){
        q_clear();save_walk();cue(SLIP_FX,58700);return;
    }
    ++LIVE[1];LIVE[12]=dec(LIVE[12]);
    switch(R.d){
    case 0:crane_step(k);break;
    case 1:case 3:case 4:puzzle_step(k);break;
    case 2:train_step(k);break;
    case 5:mirror_step(k);break;
    }
}

#ifndef IMPACT_LOGIC_ONLY
static const char *const favors[6]={
    "铁臂的电箱自动解锁，感应范围扩大",
    "灯姬的灯牌减速，站在地面也能打回高牌",
    "环的信号判定放宽，过闸额外充能",
    "白潮的净水区变宽，净化速度翻倍",
    "无色的侧盾一击即破，换边后回能",
    "棱镜每轮自动点亮第一枚镜纹"
};
static const char *const devices[6][3]={
    {"浮码头","远洋驳船","防波堤"},
    {"鞋店灯牌","巷口拱灯","屋顶招牌"},
    {"东岔口","回车线","环线总控"},
    {"取水口","过滤塔","蓄水池"},
    {"保安室","考勤处","审计室"},
    {"雾镜","海镜","月镜"}
};
static const char *const requestName[6]={
    "潮汐吊运","失色灯街","末班调度","逆流而上","纸上证人","月光合影"
};
// Three opening lines, two per completed stop, a handover and an epilogue.
// The second opening line is the selected fighter's response.
static const char *const street_lines[6][11]={
    {
        "闸口卡死了。再过一刻钟，三船人的家当都得泡水。",
        "吊车钥匙还在吗？我能帮你把货转到高处。",
        "去浮码头！吊钩荡得厉害，按住跳能稳住。对准了就按击。",
        "听见箱盖响了吗？两短一长，是从前摆渡人靠岸的暗号。",
        "远洋驳船上还有一台缝纫机，别让它沾海水。",
        "听见机子里的哗啦声了吗？老太太把零钱都缝进了布袋。",
        "防波堤边还漂着个小木箱。那是我女儿寄来的。",
        "收到了！好家伙，她在里面折了整整一百只船。",
        "我先去仓库口接你。让你挑一只，算这趟的船票。",
        "这只蓝的能漂最远。电箱的锁也给你开好了。",
        "下回她寄信，我就告诉她，今天的船长是你。"
    },{
        "白律来封店的时候，客人留了张红球鞋的订单。",
        "七年了，鞋还合脚吗？",
        "我每年都换大一码。帮我照样张把三块招牌点亮吧。",
        "柜台底下有张取货单！是渡口那个姑娘留下的。",
        "脚印绕过拱门。那边一个开关接了好几盏灯。",
        "拱灯照清了日期。七年前，她说等末班船回来就取。",
        "只差屋顶那块了。记住先调左边，电流只往右走。",
        "一开灯才发现，她在招牌背面写了四个字。等我回家。",
        "我去巷口把鞋摆好。你也来，咱们拍张照。",
        "红球鞋替她留着。广告塔的灯牌，我帮你调慢了。",
        "灯就别关了。那姑娘跑上坡的时候，一眼就能认出这儿。"
    },{
        "末班车停了七年。今晚一开闸，车库的车全出来了。",
        "我来扳道岔，你替我盯着站台。",
        "看列车要去哪一站。左键管头岔，右键管二岔，跳能减速。",
        "东岔口畅通！第一批回家的乘客刚刚全坐上车。",
        "下一段是回车线。扳杆会留在原位，可别照搬上一趟。",
        "第三扇窗下夹着张旧车票。七年前的黄灯车，终点泵房。",
        "我留了最后一盏灯。把总控台的车都送到站，它就能亮。",
        "列车到站。七年了，终于能把这句话说完。",
        "出口边的老站台见，我把灯举高些。",
        "带着这盏站台灯。过闸的时间我替你多留了一点。",
        "不用买票。等你想回来的时候，我还在这儿。"
    },{
        "我每晚给泵上发条，拧了七年，厂里的水越抽越咸。",
        "你看进水管，清水全从断口流回海里了。",
        "帮我接好三段管子吧。左右选管，击往右拧，跳往左拧。",
        "清水进来了。你等我一会儿，我去洗洗手。",
        "过滤塔还有一截管子倒装了。看蓝色的水流往哪走。",
        "滤网上全是小贝壳，原来这么多年还有东西活着。",
        "最后接到蓄水池，井口那棵树就有水喝了。",
        "冲掉盐壳以后，树皮上露出一排小孩子的手印。",
        "你在堤岸那头等我，我去取开泵的钥匙。",
        "钥匙你留着。净水阀我已经全开，白潮来了也能洗干净。",
        "你听，泵自己在转。今晚总算能睡个整觉。"
    },{
        "这一摞是抽色名单。台账里混进了三个假工号。",
        "只要找出来源，名单上的人就能回家？",
        "对。帮我看三份档案，证词要逐条对。按跳可以做记号。",
        "这张卡刷了两次门，可工人只进过一次。",
        "去考勤处查夜班记录。别漏了午夜换日。",
        "那位夜班文员没有撒谎。他的名字被借去盖了章。",
        "最后去审计室。找到通行记录里不可能发生的一次行程。",
        "多出一行空姓名。连续出勤二千五百五十七班，一天没歇。",
        "我把名单撤下来了。去天桥那头，我有件东西还给你。",
        "纸飞机是用名单折的。无色的侧盾权限，也一起撤了。",
        "最后一架落在公园里，几个孩子抢着画上自己的名字。"
    },{
        "镜子里的人比我早醒一秒，每天都抢先替我说早安。",
        "那就请她停一停，跟你一起照张相。",
        "镜影跟你反着走。让她站上蓝台，按击定住，再去金台。",
        "她第一次肯等我。可相片上怎么只有一圈雾？",
        "去海镜试试。光浪会冲淡底片，记得跳过它。",
        "我看见她的手了！她一直在举着另一面镜子。",
        "月镜里光浪更快。站上金台后也能起跳，别离开原地。",
        "原来镜子的背后，也有一片海。",
        "我去栈道尽头洗相片，等你来写上名字。",
        "这张叫第二个月。棱镜的第一道纹，我替你照亮。",
        "刚才那声早安，你听到了吗？这次是我们一起说的。"
    }
};

static void q_textbox(void){
    int id=LIVE[13],i=g.talk-1,d=R.d;
    const char *line;
    if(id==Q_INTRO)line=street_lines[d][i];
    else if(id<=Q_THIRD)line=street_lines[d][3+2*(id-1)+i];
    else if(id==Q_REMINDER)line=i?street_lines[d][2]:"下一处的位置已经标出来了，顺着路标走就好。";
    else if(id==Q_AGAIN)line=i?favors[d]:street_lines[d][10];
    else line=i?favors[d]:street_lines[d][9];
    bool reply=id==Q_INTRO&&i==1;
    bool report=id>=Q_FIRST&&id<=Q_THIRD;
    bool reward=(id==Q_TURN_IN||id==Q_AGAIN)&&i;
    const char *actor=reply?((const char*[]){"零","燎","朔夜","紫苑","比奈"})[R.fighter]:residents[d];
    rect(0,321,480,159,BLACK);
    rect(0,321,480,4,dye[d]);
    slash(14,335,115,32,8,reply?BLUE:GOLD);
    mid(75,339,2,BLACK,actor);
    if(reward)right(458,346,1,MINT,"首领战支援");
    else if(report)right(458,346,1,dye[d],"街区来电  /  已完成");
    else right(458,346,1,dye[d],requestName[d]);
    char rows[4][80];
    int count=wrap_speech(line,rows);
    for(int j=0;j<count;j++)text(21,(count==1?388:373)+j*27,2,reward?MINT:IVORY,rows[j]);
    if(reward)text(20,436,1,GOLD,id==Q_TURN_IN?"收入相册  /  生命 +30  能量 +30":"支援已就绪");
    else if(report)text(20,436,1,GOLD,"完成一站  /  能量 +12");
    right(458,436,1,BLUE,g.talk<(id==Q_INTRO?3:2)?"继续  >>":id==Q_TURN_IN?"收下纪念  >>":"回到街上  >>");
}
static void q_box(int x,int y,int w,int h,Ink c){
    rect(x-2,y-2,w+4,h+4,BLACK);
    rect(x,y,w,h,c);
}
static void q_cargo(int x,int y,Ink c){
    q_box(x-22,y-27,44,26,c);
    for(int j=-17;j<=17;j+=8)rect(x+j,y-24,4,19,DEEP);
    rect(x-22,y-5,44,3,c);
    rect(x+7,y-22,12,7,IVORY);
}
static void q_motif(int d,int x,int y,Ink c){
    // The six interactive locations have a physical silhouette on the road.
    if(d==0){
        q_box(x-39,y-122,13,121,c);
        q_box(x-45,y-125,88,13,c);
        for(int j=0;j<5;j++)slash(x-40+j*16,y-124,7,10,5,BLACK);
        int u=x+7+quest_wave(g.step,19);
        rect(u-2,y-112,4,47,IVORY);ball(u,y-62,8,GOLD);
        q_cargo(u,y-29,c);
        q_box(x-44,y-20,88,20,DEEP);
    }else if(d==1){
        q_box(x-30,y-89,60,86,DEEP);
        q_box(x-52,y-118,104,70,c);
        rect(x-48,y-114,96,62,BLACK);
        for(int i=0;i<3;i++){
            int xx=x+30*(i-1);
            ball(xx,y-86,13,dye[(i+g.step/42)%3]);
            ball(xx,y-86,8,DEEP);ball(xx-4,y-90,3,IVORY);
        }
        for(int i=0;i<4;i++)rect(x-18,y-12-7*i,36,2,DIM);
    }else if(d==2){
        q_box(x-6,y-118,12,117,GRAY);
        q_box(x-21,y-139,42,94,BLACK);
        for(int i=0;i<3;i++){
            int yy=y-121+29*i;ball(x,yy,13,DIM);
            ball(x,yy,10,g.step/33%3==i?dye[i]:DEEP);
        }
        q_box(x-31,y-17,62,17,c);
        stroke((Point){x+15,y-20},(Point){x+29,y-52},6,IVORY);
        ball(x+29,y-52,8,RED);
    }else if(d==3){
        q_box(x-42,y-43,84,42,DEEP);
        for(int k=-1;k<=1;k+=2)q_box(x+28*k-9,y-77,18,74,GRAY);
        ball(x,y-71,40,BLACK);
        ring(x,y-71,36,7,c);
        for(int i=0;i<3;i++){
            int t=(g.step+i*26)%80;
            int u=quest_wave(t,20)*3/2,vv=quest_wave(t+20,20)*3/2;
            stroke((Point){x,y-71},(Point){x+u,y-71+vv},6,c);
        }
        ball(x,y-71,11,IVORY);ball(x,y-71,6,BLACK);
    }else if(d==4){
        q_box(x-34,y-96,68,94,GRAY);
        for(int i=0;i<3;i++){
            q_box(x-30,y-90+i*29,60,26,DEEP);
            rect(x-12,y-84+i*29,24,6,c);
        }
        slash(x-23,y-131,52,33,10,BLACK);
        slash(x-21,y-129,47,30,9,IVORY);
        for(int i=0;i<3;i++)rect(x-12,y-122+i*7,24,2,DIM);
    }else{
        q_box(x-27,y-10,54,10,c);
        q_box(x-5,y-54,10,45,c);
        ball(x,y-89,42,BLACK);ball(x,y-89,37,DEEP);
        ring(x,y-89,36,3,c);ball(x,y-89,22,IVORY);
        ball(x+9,y-94,19,DEEP);
        slash(x-21,y-99,31,3,2,BLUE);
    }
}
static void quest_objects(void){
    if(LIVE[0])return;
    int i=quest_index(),y=FLOOR+g.sy;
    for(int j=0;j<3;j++){
        int x=spot(j)-g.cam;
        if(x< -80||x>560)continue;
        bool lit=j==i&&R.spoken;
        Ink c=(R.notes&(1<<j))?MINT:lit?dye[R.d]:DIM;
        q_motif(R.d,x,y,c);
        slash(x-49,y-176,93,25,6,BLACK);
        mid(x,y-169,1,lit?GOLD:c,devices[R.d][j]);
        if(lit){
            int yy=y-190+mag(g.step%42-21)/5;
            for(int h=0;h<10;h++)rect(x-9+h,yy+h,19-h*2,1,GOLD);
        }
    }
    int a=npc_x()-g.cam;
    if(a<-80||a>550)return;
    rect(a-33,y,64,5,BLACK);
    sprite(86+R.d,a,y,P.x<npc_x()?-1:1,0);
    int b=y-155+mag(g.step%36-18)/5;
    slash(a-43,b,78,28,7,BLACK);
    mid(a,b+7,1,R.favor?MINT:GOLD,residents[R.d]);
    for(int j=0;j<6;j++)rect(a-6+j,b+27+j,13-2*j,1,R.favor?MINT:GOLD);
}

static void q_help(const char *what,const char *how){
    mid(240,318,1,LIVE[12]?RED:GOLD,what);
    mid(240,343,1,IVORY,how);
}
static void draw_crane(void){
    int x=LIVE[2],hook=LIVE[6],goal=LIVE[7],hold=LIVE[3],move=LIVE[8];
    bool good=mag(hook-goal)<=22;
    bool carried=move&&move<=36?!hold:hold;
    int tip=174+(36-mag(move-36))*70/36;
    rect(19,275,442,27,RGB(12,49,85));
    for(int i=0;i<25;i++){
        int u=(19*i+LIVE[1]/2)%408;
        rect(24+u,278+(i*11)%20,5+i%12,2,i%3?BLUE:DIM);
    }
    int boat=hold?goal:LIVE[0]==2?108:356;
    for(int j=0;j<18;j++)rect(boat-48+j,266+j,96-j*2,1,j<6?BLUE:DIM);
    rect(boat-39,262,78,4,IVORY);
    if(!hold&&!carried)q_cargo(goal,268,GOLD);
    if(hold&&!carried)q_cargo(hook,268,GOLD);
    int gy=hold?264:273;
    rect(goal-23,gy,47,5,good?MINT:IVORY);
    for(int i=0;i<6;i++)rect(goal-6+i,gy+8+i,13-i*2,1,GOLD);
    q_box(32,111,416,12,GOLD);
    for(int i=0;i<21;i++)slash(35+19*i,113,9,8,5,BLACK);
    q_box(x-22,111,45,24,GRAY);rect(x-12,113,23,12,DEEP);
    for(int i=-1;i<=1;i+=2)stroke((Point){x+i*10,131},(Point){hook+i*5,tip},2,GRAY);
    if(!move)for(int i=tip+8;i<245;i+=9)rect(hook-1,i,3,5,good?MINT:GRAY);
    ball(hook,tip,10,BLACK);ball(hook,tip,7,good?MINT:PINK);
    if(carried)q_cargo(hook,tip+26,GOLD);
    q_help(LIVE[12]?"没有对准，等吊钩变绿":move?"正在收绳":hold?"对准蓝色驳船，按击卸货":"对准漂浮的货箱，按击起吊",
           "左右移动吊车  /  按住跳减摆  /  钩子变绿时按击");
}

static void draw_lights(int k){
    const char *const label[]={"青","红","黄"};
    int n=k+3,sel=QDATA[10],mask=lights_mask(k,sel);
    for(int i=0;i<n;i++){
        int x=240+(2*i-n+1)*42;
        int want=light_goal(k,i),lit=QDATA[1+i];
        if(i<n-1)rect(x+25,217,34,4,(mask&(1<<i))?BLUE:DIM);
        q_box(x-25,126,50,27,dye[want]);
        mid(x,134,1,BLACK,label[want]);
        for(int j=0;j<5;j++)rect(x-5+j,160+j,11-2*j,1,GRAY);
        ball(x,216,34,BLACK);
        ring(x,216,34,3,(mask&(1<<i))?IVORY:DIM);
        ball(x,216,25,dye[lit]);mid(x,204,2,BLACK,label[lit]);
        if(want==lit){rect(x-12,256,24,4,MINT);}
        if(i==sel){
            slash(x-26,269,46,21,5,GOLD);
            mid(x,274,1,BLACK,"选中");
        }
    }
    q_help("配成上排样张。白圈会一起变色，先调最左边。","左右选灯  /  击顺调  /  跳反调  /  青 > 红 > 黄");
}

static void q_track(int x1,int y1,int x2,int y2,Ink c){
    stroke((Point){x1,y1},(Point){x2,y2},9,BLACK);
    stroke((Point){x1,y1},(Point){x2,y2},5,c);
    stroke((Point){x1,y1},(Point){x2,y2},1,DEEP);
}
static void draw_train(int k){
    int x=LIVE[2],branch=LIVE[6],dest=LIVE[5];
    int y=201,y1=140,y2=214,y3=280;
    bool first=LIVE[3]!=0,last=LIVE[4]!=0;
    Ink c=dye[dest];
    q_track(31,201,155,201,c);
    q_track(155,201,214,y1,first?DIM:c);q_track(214,y1,430,y1,first?DIM:c);
    q_track(155,201,208,249,first?c:DIM);q_track(208,249,282,249,first?c:DIM);
    q_track(282,249,332,y2,last?DIM:c);q_track(332,y2,430,y2,last?DIM:c);
    q_track(282,249,332,y3,last?c:DIM);q_track(332,y3,430,y3,last?c:DIM);
    for(int j=0;j<3;j++){
        int b=j==0?y1:j==1?y2:y3;
        q_box(411,b-15,45,31,dye[j]);
        mid(433,b-10,2,BLACK,((const char *[]){"1","2","3"})[j]);
        if(j==dest)ring(433,b,27,3,IVORY);
    }
    for(int i=0;i<2;i++){
        int xx=i?282:155,yy=i?249:201;
        int side=(i?last:first)?1:-1;
        stroke((Point){xx,yy},(Point){xx+19,yy+side*17},6,GOLD);
        ball(xx,yy,8,BLACK);ball(xx,yy,5,GOLD);
        slash(xx-57,yy-49,66,23,6,BLACK);
        mid(xx-21,yy-43,1,GOLD,i?(last?"右  下":"右  上"):(first?"左  下":"左  上"));
    }
    if(x>155)y=branch==0?201-min(61,(x-155)*61/59):201+min(48,(x-155)*48/53);
    if(x>282&&branch!=0)y=branch==1?249-min(35,(x-282)*35/50):249+min(31,(x-282)*31/50);
    if(!LIVE[8]){
        q_box(x-26,y-23,50,24,c);
        rect(x-20,y-19,10,9,BLACK);rect(x-7,y-19,10,9,BLACK);
        rect(x+7,y-19,13,9,BLACK);
        ball(x-15,y+2,5,GRAY);ball(x+12,y+2,5,GRAY);ball(x+22,y-6,3,IVORY);
    }
    char label[72];
    aster_snprintf(label,sizeof label,"驶往 %d 站台    /    已到站 %d/%d",dest+1,QDATA[1],3+k);
    q_help(LIVE[12]?"进错站了，已安排回程。再试一次。":label,"左切头岔  /  右切二岔  /  按住跳减速");
}
static void draw_pump(int k){
    int input=k==1?1:0,output=k==1?1:2;
    const int left=150,top=113;
    int y1=top+input*60+30,y2=top+output*60+30;
    rect(58,y1-7,94,14,DIM);rect(58,y1-3,94,6,BLUE);
    rect(328,y2-7,94,14,DIM);
    q_box(31,y1-19,74,38,BLUE);mid(68,y1-12,2,BLACK,"进水");
    q_box(375,y2-19,74,38,GRAY);mid(412,y2-12,2,BLACK,"出口");
    for(int i=0;i<9;i++){
        int x=left+60*(i%3)+30,y=top+60*(i/3)+30;
        int mask=QDATA[1+i];
        bool fed=LIVE[6]&(1<<i);
        Ink flow=fed?BLUE:DIM;
        rect(x-29,y-29,58,58,i==QDATA[10]?GOLD:BLACK);
        rect(x-25,y-25,50,50,mask?DEEP:BLACK);
        if(!mask){for(int n=0;n<4;n++)slash(x-22+11*n,y-14,4,26,8,DIM);continue;}
        if(mask&1)rect(x-8,y-30,16,30,flow);
        if(mask&2)rect(x,y-8,30,16,flow);
        if(mask&4)rect(x-8,y,16,30,flow);
        if(mask&8)rect(x-30,y-8,30,16,flow);
        ball(x,y,12,flow);ball(x,y,7,fed?IVORY:GRAY);ball(x,y,4,BLACK);
        if(fed)ring(x,y,9+(LIVE[1]/3)%10,1,IVORY);
    }
    q_help(LIVE[12]?"这里是检修隔板，换一个格子":"让蓝色水流从进水管通到出口。","左右选管  /  击顺时针转  /  跳逆时针转");
}

static void draw_records(int k){
    static const char *const testimony[][2]={
        {"证词    送件员穿蓝衣，从西门进来。","那天只放行双号。哪张门卡是他的？"},
        {"证词    值夜班的小何在周二深夜出发。","23 点 40 分出发，40 分钟后从北门进站。"},
        {"证词    从南门到北门，最快也要 20 分钟。","同一扇门可以反复进出。哪份行程是伪造的？"}
    };
    static const char *const records[3][4][3]={
        {{"西门","蓝衣","17 号"},{"东门","蓝衣","32 号"},{"西门","蓝衣","26 号"},{"西门","灰衣","48 号"}},
        {{"周三","00:20","北门"},{"周二","00:20","北门"},{"周三","00:20","西门"},{"周三","00:40","北门"}},
        {{"南 / 北","09:15","09:40"},{"北 / 南","12:01","12:21"},{"南 / 南","08:40","08:46"},{"北 / 南","18:53","19:07"}}
    };
    text(32,111,1,GRAY,testimony[k][0]);text(32,132,1,IVORY,testimony[k][1]);
    for(int j=0;j<4;j++){
        int x=25+j*109,top=(j==QDATA[10]?156:166);
        bool crossed=QDATA[1]&(1<<j),pin=QDATA[2]&(1<<j);
        Ink edge=crossed?RED:j==QDATA[10]?GOLD:DIM;
        rect(x,top,102,129,edge);rect(x+4,top+4,94,121,crossed?GRAY:IVORY);
        slash(x+6,top+5,47,23,5,BLACK);
        text(x+22,top+10,1,edge,((const char *[]){"A","B","C","D"})[j]);
        if(pin){ball(x+78,top+20,10,BLACK);ball(x+78,top+20,7,PINK);}
        for(int i=0;i<3;i++){
            mid(x+51,top+39+27*i,1,BLACK,records[k][j][i]);
            rect(x+13,top+56+27*i,76,1,DIM);
        }
        if(crossed)stroke((Point){x+13,top+114},(Point){x+89,top+37},4,RED);
    }
    q_help(LIVE[12]?"这份记录不符合线索，已为你划掉。":"选中符合证词的档案。请留意时间和门的位置。","左右翻档  /  跳做记号  /  击确认");
}

static void draw_mirror(int k){
    int x=LIVE[2],mirror=LIVE[3],ghost=LIVE[6],target=LIVE[7],z=LIVE[5];
    int t=LIVE[1],height=287;
    for(int i=0;i<17;i++){
        int u=30+((i*173)%420),w=122+((i*31+t/6)%145);
        rect(u,w,3,3,i%2?IVORY:DIM);
    }
    ball(240,186,62,DIM);ring(240,186,68,1,GRAY);
    ball(240,186,58,IVORY);ball(268,174,53,DEEP);
    rect(23,height,434,14,BLACK);
    rect(ghost-25,height-2,50,8,BLUE);rect(target-25,height-2,50,8,GOLD);
    for(int i=0;i<8;i++){
        rect(ghost-21+i*6,height+8,3,2,BLUE);
        rect(target-21+i*6,height+8,3,2,GOLD);
    }
    int id=hero_sprite(z?12:0);
    sprite(LIVE[4]?hero_sprite(0):id,mirror,height-(LIVE[4]?0:z),-1,LIVE[4]?MINT:BLUE);
    sprite(id,x,height-z,1,LIVE[11]?PINK:0);
    if(k&&LIVE[10]<466){
        int u=LIVE[10];
        for(int i=0;i<16;i++)rect(u-i/2,height-1-i,i+2,1,i&1?RED:PINK);
        for(int j=0;j<3;j++)rect(u+6+j*7,height-4-j*3,6,2,PINK);
    }
    if(!LIVE[4]){
        if(mag(mirror-ghost)<=22){
            slash(171,122,132,28,6,BLACK);mid(240,130,1,MINT,"按击定住镜影");
        }
    }else{
        rect(129,119,222,13,BLACK);
        rect(132,122,LIVE[8]*216/(100+k*20),7,GOLD);
    }
    const char *line=LIVE[4]?"站到金台上，等相片显影。":"让蓝色镜影站上蓝台，按击把她定住。";
    if(LIVE[12])line=LIVE[11]?"浪头会冲淡相纸。起跳躲过它。":"镜影还没站上蓝台。";
    q_help(line,k?"左右移动  /  击定影  /  跳过红浪":"左右移动  /  击定影或松开");
}

static void quest_panel(void){
    const int k=LIVE[0]-1;
    char title[64];
    rect(6,56,468,42,BLACK);
    rect(6,98,5,211,BLACK);rect(469,98,5,211,BLACK);
    rect(6,309,468,56,BLACK);
    rect(11,98,458,211,DEEP);
    rect(6,56,468,4,dye[R.d]);
    slash(13,64,145,28,8,dye[R.d]);
    mid(89,66,2,BLACK,requestName[R.d]);
    aster_snprintf(title,sizeof title,"%s   %d / 3",devices[R.d][k],k+1);
    text(184,73,1,IVORY,title);
    right(450,73,1,BLUE,"闪  /  离开");
    switch(R.d){
    case 0:draw_crane();break;
    case 1:draw_lights(k);break;
    case 2:draw_train(k);break;
    case 3:draw_pump(k);break;
    case 4:draw_records(k);break;
    case 5:draw_mirror(k);break;
    }
}

static void quest_hints(void){
    if(g.talk){q_textbox();return;}
    if(LIVE[0]){quest_panel();return;}
    char caption[96];const char *tip;
    int i=quest_index();
    bool pending=R.spoken&&!R.favor;
    if(g.local==3)tip="按击进入下一处";
    else if(g.local==2)tip=R.favor?"按击叙旧，向右到出口":R.notes==7&&R.spoken?"按击交付委托，获得首领战支援":"按击交谈，或继续向右走";
    else if(g.local>=4&&g.local<=6)tip="按击开始操作，按闪可随时离开";
    else if(g.tag&&g.notice==3)tip="纪念照已收入相册，首领战支援已激活";
    else if(R.favor)tip="向右走，到出口按击前往下一处";
    else if(!pending)tip="找居民接委托，也可直接前往右侧出口";
    else{
        int dx=(i<3?spot(i):npc_x())-P.x;
        aster_snprintf(caption,sizeof caption,"%s  %s  /  %s",dx<0?"<< 向左":"向右 >>",
            i<3?devices[R.d][i]:residents[R.d],i<3?"按击操作":"交付委托");
        tip=caption;
    }
    slash(53,345,365,26,8,BLACK);mid(239,352,1,GOLD,tip);
    if(g.walkAge<72||pending||g.tag){
        slash(11,67,183,33,8,BLACK);
        mid(106,71,2,R.favor?MINT:IVORY,R.favor?treasures[R.d]:pending?requestName[R.d]:places[R.d][ROAD]);
    }
    if(g.cam+480<gate_x()){
        slash(367,76,104,28,5,BLACK);
        mid(421,83,1,BLUE,"出口  >>");
    }
}
#endif
