#include "blade.h"
typedef struct {int id,hx,hz,tx,tz;} SwordCel;
#include "shion_points.h"

// Zero-based 16 ms ticks. A pose is held until the next drawing. A bend
// describes the short arc INTO this drawing. Hit 1/2/3 starts a separate
// contact window, 0 is anticipation or follow-through only.
typedef struct {uint8_t tick,cel;int8_t dx,dz,bend;uint8_t hit;} Key;
enum { GUARD, LOW, RUN, PASS, DRAW, PIERCE, TWIST, LIFT, KNEEL, REACH,
       SLIDE_CEL, FALL, TUCK, SKY, PLUNGE, CROUCH, BACK, HIGH, LONG, DOWN,
       COIL, GROUND, DIAGONAL, APEX, TURN, FOLLOW, SKIM, END };
#define K(t,p,x,z,b,h) {t,p,x,z,b,h}
#define STOP {255,0,0,0,0,0}
static const Key down[]={
    K(0,HIGH,-6,0,0,0),K(2,DIAGONAL,-3,0,2,0),K(4,LONG,5,0,2,1),
    K(6,FOLLOW,24,0,2,0),K(8,DOWN,6,0,1,0),K(11,LOW,3,0,0,0),STOP};
static const Key up[]={
    K(0,GROUND,4,0,0,0),K(2,SKIM,8,0,-3,1),K(5,LONG,7,0,-2,0),
    K(7,DIAGONAL,5,0,-2,0),K(9,HIGH,1,0,-2,0),K(12,GUARD,0,0,0,0),STOP};
static const Key turn[]={
    K(0,BACK,-6,0,0,0),K(2,HIGH,-4,0,5,0),K(4,LONG,7,0,3,1),
    K(6,DOWN,12,0,3,0),K(8,END,7,0,0,0),K(10,TURN,2,0,0,0),
    K(12,LONG,9,0,1,2),K(14,FOLLOW,9,0,2,0),K(17,LOW,2,0,0,0),STOP};
static const Key rise[]={
    K(0,COIL,1,0,0,0),K(2,GROUND,5,0,0,0),K(4,LONG,7,0,-2,1),
    K(6,DIAGONAL,8,0,-2,1),K(8,APEX,4,0,-2,0),K(13,LIFT,2,0,0,0),
    K(18,TUCK,0,0,0,0),STOP};
static const Key heavy[]={
    K(0,BACK,-11,0,0,0),K(3,HIGH,-7,0,4,0),K(5,DIAGONAL,4,0,1,0),
    K(6,LONG,13,0,1,1),K(9,SKIM,17,0,2,0),K(11,DOWN,15,0,2,0),
    K(15,GROUND,10,0,0,0),K(19,LOW,6,0,0,0),K(22,GUARD,0,0,0,0),STOP};
static const Key rush[]={
    K(0,SLIDE_CEL,0,0,0,0),K(2,TURN,-4,0,0,0),K(4,LONG,10,0,2,1),
    K(7,SKIM,14,0,2,0),K(10,DOWN,9,0,2,0),K(14,LOW,3,0,0,0),STOP};
static const Key air[]={
    K(0,TUCK,-4,0,0,0),K(2,APEX,-2,0,0,0),K(4,SKY,11,0,4,1),
    K(6,PLUNGE,14,0,2,1),K(11,TUCK,0,0,0,0),STOP};
static const Key dive[]={
    K(0,LIFT,-2,0,0,0),K(1,SKY,7,0,3,1),K(3,PLUNGE,12,0,2,1),
    K(8,CROUCH,4,0,0,0),STOP};
static const Key parry[]={
    K(0,GUARD,-3,0,0,0),K(17,HIGH,-8,0,0,0),K(20,DIAGONAL,-1,0,2,0),
    K(21,LONG,8,0,2,1),K(24,DOWN,13,0,3,0),K(27,LOW,3,0,0,0),STOP};
static const Key reply[]={
    K(0,HIGH,-4,0,0,0),K(2,LONG,10,0,3,1),K(4,DOWN,12,0,3,0),
    K(6,GROUND,8,0,0,0),K(8,SKIM,13,0,-2,2),K(10,DIAGONAL,9,0,-2,0),
    K(13,HIGH,4,0,-2,0),K(17,GUARD,0,0,0,0),STOP};
static const Key split[]={
    K(0,SLIDE_CEL,0,0,0,0),K(2,SKIM,12,0,-1,1),K(4,DIAGONAL,8,0,-2,0),
    K(6,HIGH,3,0,0,0),K(7,LONG,10,0,3,2),K(9,DOWN,7,0,2,0),
    K(11,END,-3,0,0,0),K(12,GROUND,0,0,0,0),K(13,SKIM,11,0,-2,3),
    K(15,DIAGONAL,6,0,-2,0),K(17,GUARD,0,0,0,0),STOP};
static const Key moon[]={
    K(0,APEX,0,0,0,0),K(2,SKY,10,0,3,1),K(4,PLUNGE,10,0,2,1),
    K(7,TUCK,-4,0,0,0),K(9,APEX,-2,0,0,0),K(11,SKY,11,0,3,2),
    K(13,PLUNGE,10,0,2,2),K(18,CROUCH,3,0,0,0),K(22,LOW,1,0,0,0),STOP};
static const Key eclipse[]={
    K(0,COIL,-6,0,0,0),K(3,GROUND,-1,0,0,0),K(5,SKIM,10,0,-2,1),
    K(7,DIAGONAL,7,0,-2,0),K(9,APEX,0,0,-2,0),K(10,HIGH,-4,0,0,0),
    K(13,LONG,11,0,3,2),K(15,DOWN,10,0,3,0),K(17,COIL,0,0,0,0),
    K(18,TURN,-4,0,0,0),K(21,LONG,14,0,2,3),K(24,SKIM,14,0,2,0),
    K(26,END,0,0,0,0),K(29,BACK,-12,0,0,0),K(32,HIGH,-5,0,5,0),
    K(34,LONG,16,0,4,4),K(36,DOWN,12,0,3,0),K(41,LOW,6,0,0,0),
    K(45,GUARD,0,0,0,0),STOP};
static const Key *const actions[]={
    [JAB]=down,[CROSS]=up,[KICK]=turn,[RISE]=rise,[HEAVY]=heavy,
    [COUNTER]=reply,[RUSH_HIT]=rush,[AIR]=air,[DIVE]=dive,[ART]=parry,
    [SHIFT]=split,[RIPOSTE]=reply,[DESCENT]=moon,[ULT]=eclipse
};
Edge blade_frame(int move,int t){
    if((unsigned)move>=sizeof actions/sizeof actions[0]||!actions[move])return (Edge){0};
    const Key *k=actions[move];
    while(k[1].tick<=t&&k[1].tick!=255)k++;
    const SwordCel *p=swords+k->cel;
    return (Edge){p->id,k->dx,k->dz,p->hx+k->dx,p->hz+k->dz,p->tx+k->dx,p->tz+k->dz,
        k->tick==t?k->bend:0,k->hit};
}
int blade_reach(Edge e){
    // Allow for the target's visible half width, as for the ranged roster.
    return max(0,e.tx)+26;
}
void blade_track(void){
    // History belongs to physical simulation ticks. Hit stop holds the
    // drawing, and a change of direction or a teleport starts a new stroke.
    Edge e=blade_frame(P.act,P.time);
    int x=P.x+P.dir*e.tx-(P.dir<0),z=P.z+e.tz;
    if(!e.id||g.blade.serial!=g.attackSerial||P.act!=g.blade.act||P.dir!=g.blade.dir||
       (g.blade.n&&mag(x-g.blade.trail[0].x)>235))g.blade.n=0;
    g.blade.serial=g.attackSerial;g.blade.act=P.act;g.blade.dir=P.dir;
    if(!e.id)return;
    int n=min(7,g.blade.n);
    for(int i=n;i>0;i--)g.blade.trail[i]=g.blade.trail[i-1];
    g.blade.trail[0].x=x;g.blade.trail[0].z=z;
    g.blade.trail[0].bend=e.bend*P.dir;
    g.blade.n=n+1;
}
