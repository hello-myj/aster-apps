#include "rush.h"

int distance(Point a,Point b){
    int n=d2(a,b),x=0;
    for(int k=512;k;k>>=1)if(sq(x+k)<=n)x+=k;
    return x;
}

void setup(Run *r){
    r->guard=has(r,GUARD);
    r->turn=0;
    r->marks=0;
    for(int i=0;i<N;i++)r->u[i]=(Unit){0};
    const char *map=levels[r->d][r->room].pattern;
    int n=0;
    if(chief(r)){
        int hp=10+2*r->d+5*r->hard;
        r->u[n++]=(Unit){{240,148},BOSS,(r->d+1)%3,hp,hp,1};
    }
    for(int j=0;j<20;j++){
        Point p={60+90*(j%5),103+88*(j/5)};
        if(r->hard)p.x=480-p.x;
        int ch=map[j];
        if(ch=='.')continue;
        if(ch=='@'){r->p=p;continue;}
        if(ch=='+'){r->u[n++]=(Unit){p,REFILL,3,1,1,0};continue;}
        int kind=(ch-'a')/3,hue=(ch-'a'+r->hard+r->d*(r->room>0))%3;
        int hp=(int[]){1,3,2,2}[kind]+(r->d>=3)+(r->d>=5&&kind!=DRONE)+r->hard;
        int wait=1+(j*7+n+r->room)%3;
        if(!r->room&&!r->d&&!r->hard)wait=2;
        if(r->hard||r->d>=2)wait=min(wait,2);
        if(r->d==4&&kind==SPIDER){++hp;wait=1;}
        r->u[n++]=(Unit){p,kind,hue,hp,hp,wait};
    }
}

void choose(Run *r,int k){
    if(k==HEAL){r->hp=r->life;r->energy=POWER;}
    else {
        r->chips|=1u<<k;
        if(k==VITAL){r->hp+=2;r->life+=2;}
    }
}

void deal(const Run *r,int cards[3]){
    unsigned z=r->seed+13*r->room;
    unsigned taken=r->chips;
    for(int i=0;i<3;i++){
        z=z*1664525u+1013904223u;
        int k=(z>>8)%CHIPS;
        if(i==2&&r->hp<=3&&!(taken>>HEAL&1))k=HEAL;
        while(taken>>k&1)k=(k+1)%CHIPS;
        cards[i]=k;
        taken|=1u<<k;
    }
}

// The first link can always reach one target, even across a diagonal.
// Every following link spends from the same pool. A can adds 190.
bool append(const Run *r,Line *l,int i){
    if(i<0||i>=N||r->u[i].hp<=0||l->n>=N)return false;
    for(int j=0;j<l->n;j++)if(l->ids[j]==i)return false;
    const Unit *u=r->u+i;
    int cost=distance(l->n?r->u[l->ids[l->n-1]].p:r->p,u->p);
    if(!l->n)cost=min(cost,ink(r));
    if((r->hero==SAKU&&l->n==2)||l->boost)cost=0;
    if(l->spent+cost>ink(r))return false;
    l->spent+=cost;
    l->ids[l->n++]=i;
    if(u->kind==REFILL)l->spent-=190;
    else l->mask|=1<<u->hue;
    l->end=u->p;
    return true;
}

void rebuild(const Run *r,Line *l,int n){
    l->n=l->spent=l->mask=0;
    l->end=r->p;
    for(int j=0;j<n;j++)append(r,l,l->ids[j]);
}

// Rectangles are the single source for both the warning stripes and damage.
int zones(const Run *r,int i,Box out[4]){
    int t=r->turn;
    if(i==N){
        if(chief(r))return 0;
        if(r->d==2){out[0]=(Box){0,62+(t%4)*88,480,82};return 1;}
        if(r->d==3){out[0]=(Box){t%2?325:0,58,155,359};return 1;}
        if(r->d==5){out[0]=(Box){40+90*(t%4),58,120,359};return 1;}
        return 0;
    }
    const Unit *u=r->u+i;
    if(!u->hp||u->wait!=1)return 0;
    int x=u->p.x,y=u->p.y;
    switch(u->kind){
    case DRONE:out[0]=(Box){x-47,58,94,359};return 1;
    case HOUND:out[0]=(Box){x-116,y-116,232,232};return 1;
    case TV:out[0]=(Box){0,y-49,480,98};return 1;
    case SPIDER:out[0]=(Box){0,y-36,480,72};out[1]=(Box){x-36,58,72,359};return 2;
    case BOSS:break;
    default:return 0;
    }
    int e=(u->hp*2<=u->cap)?25:0;
    switch(r->d){
    case 0:
        x=(int[]){60,150,240,150}[t%4];
        out[0]=(Box){x-48-e,58,96+2*e,359};
        out[1]=(Box){432-x-e,58,96+2*e,359};return 2;
    case 1:
        out[0]=(Box){0,58+88*(t%2),480,88+e};
        out[1]=(Box){0,234+88*(t%2),480,88+e};return 2;
    case 2:
        y=(int[]){103,191,279,369,279,191}[t%6];
        out[0]=(Box){0,y-48-e,480,96+e*2};
        out[1]=(Box){0,424-y-e,480,96+e*2};return 2;
    case 3:out[0]=(Box){t%2?240-e:0,58,240+e,359};return 1;
    case 4:
        if(t%2){out[0]=(Box){105-e,131-e,270+2*e,200+2*e};return 1;}
        out[0]=(Box){0,58,105+e,359};out[1]=(Box){375-e,58,105+e,359};
        out[2]=(Box){0,58,480,74+e};out[3]=(Box){0,330-e,480,87+e};return 4;
    default:
        out[0]=(Box){(t*137)%325,58,155+e,359};
        out[1]=(Box){0,58+(t*97)%235,480,124+e};return 2;
    }
}

static int bitcount(int m){return (m&1)+((m>>1)&1)+((m>>2)&1);}

Forecast predict(const Run *r,const Line *l){
    Forecast f={0};
    int prev=-1,first=-1,last=-1,count=0;
    for(int j=0;j<l->n;j++){
        int i=l->ids[j];
        const Unit *u=r->u+i;
        if(u->kind==REFILL){f.hit[i]=1;f.points+=150;continue;}
        if(first<0)first=i;
        last=i;
        f.hit[i]=1+l->boost;
        if(prev>=0&&(prev+1)%3==u->hue)f.hit[i]+=1+has(r,COIL);
        prev=u->hue;
        ++count;
    }
    if(first<0)return f;
    if(r->hero==RYO)f.hit[first]++;
    f.hit[last]+=2*has(r,KNIFE);
    f.shock=bitcount(l->mask)>=(r->hero==SHION?2:3);
    f.win=1;
    for(int i=0;i<N;i++){
        const Unit *u=r->u+i;
        if(!u->hp||u->kind==REFILL)continue;
        if(f.shock)f.hit[i]+=1+has(r,FUSE)+(u->kind==BOSS);
        if(has(r,RIPPLE)&&count>=3&&d2(l->end,u->p)<=sq(120))f.hit[i]+=2;
        if(f.hit[i]>=u->hp)f.kills++;
        else if(!chief(r)||u->kind==BOSS)f.win=0;
    }
    if(!f.win){
        for(int i=0;i<=N;i++){
            if(i<N&&f.hit[i]>=r->u[i].hp)continue;
            Box boxes[4];int m=zones(r,i,boxes);
            for(int k=0;k<m;k++)if(inside(l->end,boxes[k])){
                f.damage+=(i<N&&r->u[i].kind==BOSS)?2:1;
                break;
            }
        }
        f.damage=min(f.damage,3)+(r->turn>=limit(r));
        if(f.damage&&r->guard){f.damage=0;f.block=1;}
    }
    f.gain=(l->boost?4*has(r,CHARGE):min(POWER,r->energy+count+2*(r->hero==HINA)));
    f.points+=100*f.kills+count*count*25+200*f.shock+50*(f.damage==0);
    return f;
}

void resolve(Run *r,const Line *l,const Forecast *f){
    r->p=l->end;
    r->turn++;
    r->turns++;
    r->energy=f->gain;
    r->score+=f->points;
    r->best=max(r->best,l->n);
    r->bursts+=f->shock;
    if(f->block)r->guard=0;
    if(f->shock&&r->hero==SUI)r->hp=min(r->hp+1,r->life);
    r->hp=max(0,r->hp-f->damage);
    r->hurt+=f->damage;
    for(int i=0;i<N;i++){
        Unit *u=r->u+i;
        u->hp=max(0,u->hp-f->hit[i]);
        if(!u->hp||u->kind==REFILL)continue;
        if(--u->wait<=0)u->wait=u->kind==BOSS?1:2;
        if(r->d==1||u->kind==BOSS||r->d==5)u->hue=(u->hue+1)%3;
    }
    if(chief(r)&&!f->win){
        // Re-arm one empty socket per beat, two in phase II.
        int need=1+(r->u[0].hp*2<=r->u[0].cap);
        for(int j=0;j<7&&need;j++){
            int i=1+(j+r->turn)%7;
            Unit *u=r->u+i;
            if(u->kind==REFILL||u->hp||d2(u->p,r->p)<sq(62))continue;
            u->hp=u->cap=1+(r->d>=3)+r->hard;
            u->wait=2;
            u->hue=(r->turn+j+1)%3;
            --need;
        }
    }
}
