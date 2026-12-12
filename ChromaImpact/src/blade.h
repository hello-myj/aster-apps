#pragma once
#include "app.h"

// Signed displacements from the standing root, positive z is up.
typedef struct {int id,dx,dz,hx,hz,tx,tz,bend,hit;} Edge;
Edge blade_frame(int move,int tick);
int blade_reach(Edge edge);
void blade_track(void);
void blade_draw(void);
void blade_glint(void);
void blade_impact(const Fx *fx);
void blade_crescent(int x,int y,int dir,int age);
