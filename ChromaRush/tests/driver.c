// Offline route finder. Compiled to a separate test module, never into the app.
// Execute the normal touch handler with straight-line strokes; no stage skips.
#include "../src/game.c"
Save save;
void music(int a){(void)a;}
void cue(int a,int b){(void)a;(void)b;}
void paint(Point a,Point b){(void)a;(void)b;}
void backdrop(int a){(void)a;}
void reset_canvas(void){}
void store(void){++save.serial;}
static Point route[N+1],best[N+1];
static int bestValue,depth,cap;
int output[32];

static void tryMoves(Point a,int n){
    for(int i=0;i<N;i++){
        if(!R.u[i].hp)continue;
        bool used=false;
        for(int j=0;j<L.n;j++)if(L.ids[j]==i)used=true;
        if(used)continue;
        Line old=L;int prev=previous;
        Point b=R.u[i].p;
        trace(n==0?b:a,b);
        if(L.n>old.n&&L.ids[L.n-1]==i){
            route[n]=b;
            if(L.mask){
                int value=50000*F.win-380*F.damage+F.kills*44+F.shock*80+L.n*5;
                for(int k=0;k<N;k++)value+=min(R.u[k].hp,F.hit[k])*(R.u[k].kind==BOSS?178:26);
                if(value>bestValue){
                    bestValue=value;
                    depth=n+1;
                    for(int j=0;j<depth;j++)best[j]=route[j];
                }
                // Finish in open space when the final target stands in a danger lane.
                if(F.damage&&cap>=3&&value+F.damage*380>bestValue){
                    Line temp=L;
                    int last=previous;
                    for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
                        Point at={clamp(b.x+dx*72,30,450),clamp(b.y+dy*72,88,387)};
                        L=temp;previous=last;trace(b,at);
                        if(L.n!=temp.n||F.damage)continue;
                        int safe=50000*F.win+F.kills*44+F.shock*80+L.n*5-3;
                        for(int k=0;k<N;k++)safe+=min(R.u[k].hp,F.hit[k])*(R.u[k].kind==BOSS?178:26);
                        if(safe>bestValue){
                            bestValue=safe;depth=n+2;
                            for(int j=0;j<=n;j++)best[j]=route[j];
                            best[n+1]=at;
                        }
                    }
                    L=temp;previous=last;
                }
            }
            if(n+1<cap)tryMoves(b,n+1);
        }
        L=old;previous=prev;
    }
}

int plan(int n){
    previous=-1;
    bestValue=-99999;depth=0;
    cap=n;
    tryMoves(R.p,0);
    for(int i=0;i<depth;i++){output[2*i]=best[i].x;output[2*i+1]=best[i].y;}
    return depth;
}
int favor(void){
    int value=-1,bestcard=0;
    int pref[]={8,14,6,13,7,2,4,9,4,5};
    for(int i=0;i<3;i++){
        int k=v.cards[i],score=pref[k];
        if(k==HEAL&&R.hp<=2)score=18;
        if(score>value){value=score;bestcard=i;}
    }
    return bestcard;
}
void init(void){save=(Save){0};v=(View){0};show(TITLE);}
void testStart(int district,int who,int hard,int seed){
    init();v.d=district;v.hero=who;v.hard=hard;
    save.serial=seed;start();
}
int state(void){
    output[0]=v.scene;output[1]=R.d;output[2]=R.room;output[3]=R.hp;
    output[4]=R.energy;output[5]=R.turn;output[6]=R.turns;output[7]=R.hurt;
    output[8]=v.phase;output[9]=v.won;output[10]=R.score;output[11]=R.bursts;
    output[12]=R.chips;output[13]=R.best;output[14]=save.cleared;
    return (int)(uintptr_t)output;
}
void input(int action,int x,int y){touch(action,(Point){x,y});}
