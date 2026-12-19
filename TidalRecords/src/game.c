#include "game.h"
// Par awards a gold pressing. Relaxed play continues beyond par without a timer.
const Stage stages[LEVELS]={
    {3, 4,{ANY},      {20}},
    {3, 6,{1,2},      {14,14}},
    {3, 7,{LONG,ANY}, {3,56}},
    {4, 6,{FOAM,ANY}, {10,35}},
    {4, 8,{FOAM,3},   {14,18}},
    {4, 9,{FOAM,LONG},{20,4}},
    {4, 6,{DISC,ANY}, {1,34}},
    {4, 9,{DISC,0},   {2,19}},
    {4,10,{DISC,FOAM},{3,20}},
    {4, 6,{RING,ANY}, {1,39}},
    {4, 9,{RING,2},   {3,20}},
    {4,10,{RING,DISC},{3,3}},
    {5, 9,{4,LONG},   {18,3}},
    {5,10,{4,FOAM},   {22,20}},
    {5,11,{DISC,ANY}, {3,86}},
    {5,12,{LONG,RING},{5,3}},
    {5,11,{DISC,FOAM},{3,28}},
    {5,14,{RING,ANY}, {4,126}}
};
Profile user;
Board *board;
int level,freePlay,catchCount;
static Board freeBoard;
Path chain,hint;
Fall fall;
static uint32_t rnd(int n){
    uint32_t x=board->rng;
    x^=x<<13; x^=x>>17; x^=x<<5;
    board->rng=x;
    return x%(uint32_t)n;
}
int unlocked(void){
    int i=0; while(i<LEVELS && user.stars[i]) ++i;
    return i;
}
int grade(void){
    int par=stages[level].par;
    return board->moves<=(uint32_t)par?3:board->moves<=(uint32_t)(par+4)?2:1;
}
int adjacent(int a,int b){
    return a!=b && mag(a%SIDE-b%SIDE)<=1 && mag(a/SIDE-b/SIDE)<=1;
}
// Return 1 for forward, -1 for undo. The first cell closes a loop of four or more.
int extend(Path *p,int i){
    if(i<0||i>=N||board->tile[i]>=DISC)return 0;
    if(p->n){
        int end=p->at[p->n-1];
        if(p->ring){
            if(i==end){p->ring=0;return -1;}
            return 0;
        }
        if(!adjacent(i,end)||board->tile[i]!=board->tile[end])return 0;
        if(p->n>1&&p->at[p->n-2]==i){p->n--;return -1;}
        if(p->n>=4&&p->at[0]==i){p->ring=1;return 1;}
        FOR(k,p->n)if(p->at[k]==i)return 0;
    }
    p->at[p->n++]=i;
    return 1;
}
static int amount(int type){
    FOR(i,2)if(stages[level].type[i]==type)return board->left[i];
    return 0;
}
static int best,budget;
static void search(Path *p,uint64_t seen){
    if(--budget<0)return;
    int tail=p->at[p->n-1];
    if(p->n>=3){
        int ring=p->n>=4&&adjacent(tail,p->at[0]);
        int points=p->n*2+ring*12+(p->n>=6?10:0);
        if(amount(board->tile[tail]))points+=10;
        if(ring&&amount(RING))points+=28;
        if(amount(LONG)&&p->n>=5)points+=14;
        FOR(k,p->n){
            int cell=p->at[k];
            points+=6*board->foam[cell];
            for(int j=cell-SIDE;j>=0;j-=SIDE)if(board->tile[j]==DISC)points+=7;
        }
        if(points>best){hint=*p;hint.ring=ring;best=points;}
        if(p->n==7)return;
    }
    for(int row=max2(0,tail/6-1);row<=min2(5,tail/6+1);row++)
        for(int col=max2(0,tail%6-1);col<=min2(5,tail%6+1);col++){
            int i=row*6+col;
            if((seen&(1ULL<<i))||board->tile[i]!=board->tile[tail])continue;
            p->at[p->n++]=i;
            search(p,seen|(1ULL<<i)); --p->n;
        }
}
void find_hint(void){
    hint=(Path){0};best=0;
    FOR(i,N)if(board->tile[i]!=DISC){
        Path p={.n=1,.at={i}};
        budget=70;search(&p,1ULL<<i);
    }
}
// Re-deal creatures only. Keep the records, their heights and unbroken bubbles.
static void deal(void){
    int colors=stages[level].colors;
    FOR(i,N)if(board->tile[i]!=DISC)board->tile[i]=rnd(colors);
    // At most three records leave space for at least one complete 2x2 block.
    int start=rnd(25);
    FOR(n,25){
        int t=(n+start)%25, a=t/5*6+t%5;
        if(board->tile[a]==DISC||board->tile[a+1]==DISC||
           board->tile[a+6]==DISC||board->tile[a+7]==DISC)continue;
        int c=rnd(colors);
        board->tile[a]=board->tile[a+1]=board->tile[a+6]=board->tile[a+7]=c;
        break;
    }
    find_hint();
}
void start_free(uint32_t seed){
    freePlay=1;level=4;catchCount=0;
    board=&freeBoard;
    *board=(Board){.rng=seed|1u};
    chain=(Path){0};fall=(Fall){0};
    deal();
}
void start_board(int index,int restart){
    freePlay=0;
    level=index;
    board=&user.runs[index];
    chain=(Path){0};fall=(Fall){0};
    if(board->rng&&!restart){find_hint();return;}
    *board=(Board){.rng=0xa3614b29u+level*5791u};
    FOR(i,2)board->left[i]=stages[level].amount[i];
    int foam=amount(FOAM);
    for(int n=0;n<foam;n++)board->foam[(n*13+level*7)%36]=1;
    int discs=amount(DISC);
    const int cells[]={7,10,3};
    FOR(i,discs)board->tile[cells[i]]=DISC;
    deal();
    if(!level){
        const char *pattern="211120" "020210" "200112" "212000" "121210" "022122";
        FOR(i,N)board->tile[i]=pattern[i]-'0';
        hint=(Path){.n=3,.at={1,2,3}};
    }
}
void reshuffle(void){
    chain=(Path){0};fall=(Fall){.remix=1};
    board->moves++;
    deal();
    FOR(i,N)fall.drop[i]=1;
}
int clear_path(void){
    if(chain.n<3)return 0;
    int score[EMPTY]={0};
    fall=(Fall){0};
    memcpy(fall.old,board->tile,N);
    FOR(k,chain.n){
        int a=chain.at[k];
        fall.gone[a]=1;
        if(chain.ring){
            FOR(j,N)if(board->tile[j]==board->tile[a])fall.gone[j]=1;
        }else if(chain.n>=6){
            FOR(j,N)if(adjacent(a,j)&&board->tile[j]!=DISC&&
                       (a%6==j%6||a/6==j/6))fall.gone[j]=1;
        }
    }
    score[RING]=chain.ring;
    score[LONG]=(chain.n>=5);
    FOR(i,N)if(fall.gone[i]){
        score[board->tile[i]]++;
        score[ANY]++;fall.count++;
        // A bubble is anchored to its square. A pop also reaches the four edges.
        FOR(j,N)if(board->foam[j]&&(i==j||(adjacent(i,j)&&(i%6==j%6||i/6==j/6)))){
            board->foam[j]=0; fall.cracked[j]=1; score[FOAM]++;
        }
    }
    FOR(x,6){
        int dest=30+x;
        for(int i=dest;i>=0;i-=6){
            if(fall.gone[i])continue;
            if(dest>=30&&board->tile[i]==DISC){
                score[DISC]++;fall.records++;fall.gone[i]=1;continue;
            }
            board->tile[dest]=board->tile[i];
            fall.drop[dest]=(dest-i)/6;
            dest-=6;
        }
        int count=dest/6+1;
        for(;dest>=0;dest-=6){
            board->tile[dest]=rnd(stages[level].colors);
            fall.drop[dest]=count;
        }
    }
    board->moves++;
    FOR(i,2){
        int d=score[stages[level].type[i]];
        board->left[i]=max2(0,(int)board->left[i]-d);
    }
    chain=(Path){0};
    if(freePlay)catchCount+=fall.count;
    if(!freePlay&&!(board->left[0]+board->left[1])){
        user.stars[level]=max2(grade(),user.stars[level]);
        board->rng=0;
        return 1;
    }
    find_hint();
    if(!hint.n){deal();fall.remix=1;}
    return 0;
}
