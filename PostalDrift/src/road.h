#pragma once
#include "game.h"
typedef enum { CLOCK, LETTERS, CORNERS, CARE, FLAGS, VS, AIR, PASS, TRAIL, PATROL, SPRINT } Task;
typedef enum { COIN, ENVELOPE, GATE, JET, RAMP, BLOCK, HAZARD, VAN, CLOCKBOX } Thing;
typedef enum { OPEN, BRIDGE, TUNNEL, COAST, FORK } Terrain;
enum { MAX_SECTION = 96, ITEMS = 416, FX_LIMIT = 80, SECTORS = 4 };
typedef struct {
    const char *name, *route;
    Task task;
    int goal, traffic, rating;
} Order;
typedef struct {
    int begin, end;
    float k;
    int type;
} Section;
typedef struct {
    float z, x, speed;
    int id, kind, used, skin;
    float origin;
    float change;
    int blinker;
} Prop;
typedef struct {
    float x, y, vx, vy;
    int age, life, size, kind;
    Ink c;
} Particle;
typedef struct {
    int id, region, car, paint, count, n, end, goal, difficulty, limit, gold, hard;
    Task task;
    Section arc[MAX_SECTION];
    Prop item[ITEMS];
    int stage, frames, t, ready, foe_side, centis, bend, teacher, reminder, grace;
    float z, x, vx, speed, yaw, curve, cam, drift, draft, turn, shoulder, heading;
    float foe_z, foe_x, foe_speed, foe_yaw;
    int active, boost, shield, power, energy, charge, air, max_air, wind, slip, hit, combo, combo_t;
    int bends, near, points, post, cash, hurt, gates, jumps, passes, tows, perfect, land;
    int rev, skid, lock, skill, aim, streak, counter, guard;
    int announcement, ticker, foe_fx, rival, foe_move, warning;
    int clocks, clock_gain, brake, goal_reached;
    int best_combo, fastest, won, lost, reason, stars;
    char shout[72], call[72];
    Ink shout_color;
    Particle fx[FX_LIMIT];
    int next_fx;
    int tune[3], equipped;
    int segments, stage_end[SECTORS], grant[SECTORS], sector, split_fx, split_added, bonus_gate;
    int heat, overheat, throttle;
    float spool, surge, banking;
    int pass_side, whip;
    int warning_sfx;

} Race;

extern Race r;
static inline float chrono_lane(int i) {
    return (i + r.region) % 2 ? -0.47f : 0.47f;
}
extern const Order orders[ORDERS + REMIX];
extern const char *const goals[], *const lesson[];
extern const int motor_specs[CARS][3];
int length_of(int id);
void race_init(int id, int car);
void race_tick(void);
void race_render(void);
int pass_count(void);
int target_value(void);
int target_full(void);
int extra_goal(int id);
void star_text(char *s, int n, int id);
int task_value(Task t);
int race_limit(int id);
int pace_limit(int id, int pace);
int race_gold(int id);
int race_time(void);
void goal_text(char *s, int n, int id);
float curvature(float z);
int section_at(float z);
void hud(void);
void sparks(int x, int y, Ink c, int amount, int kind);
int player_center(void);
void burnout_particles(void);
void clip_begin(void);
void clip_capture(void);
void clip_finish(void);
void clip_step(int dt);
bool clip_load(int id);
bool visible_shadow(float *gap, float *x, int *pose, int *lift);
int shadow_time(void);
void clip_camera(void);
void route_card(void);
int player_height(void);
void shout(const char *s, Ink c);
void intercom(const char *s);
void finish_line(void);
