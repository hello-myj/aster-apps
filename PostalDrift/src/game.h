#pragma once
#include "draw.h"

typedef enum {
    TITLE,
    HUB,
    ROUTES,
    DETAILS,
    LETTER,
    DRIVE,
    FINISH,
    RESULT,
    PAUSED,
    GARAGE,
    TUNING,
    PLAYLIST,
    ALBUM,
    GALLERY,
    RECORDS,
    SETTINGS,
    GUIDE,
    TOWN,
    LOCAL,
    ENDING,
    RELAY,
    RUN_END,
    BREAK,
    PRACTICE,
    FILM,
    TUNES
} Scene;
typedef enum { MAIN, EXTRA, MARATHON, CRUISE } Mode;
typedef enum {
    NONE,
    BEGIN,
    RETURN,
    RESUME,
    SETUP,
    LEARN,
    HOME,
    BOARD,
    ADVANCE,
    CHANGE,
    SHOP,
    QUIT,
    AGAIN,
    SKIP,
    CHALLENGE,
    RECORD,
    PICK,
    PLAY,
    MUSIC,
    BUY,
    COAT,
    TUNE,
    UPGRADE,
    ACCESSORY,
    INFO,
    OPEN_ALBUM,
    RADIO,
    PLAY_TRACK,
    VOLUME,
    STREET,
    DELIVERY,
    INTERACT,
    PICKUP,
    GO_RELAY,
    START_RELAY,
    CREDIT,
    ART,
    SLOT,
    PHOTO,
    VIEW,
    TRACK,
    PREVIEW,
    TRIAL,
    ROUND,
    RETAKE,
    THEME_PLAYER
} Action;
enum { EASY = 0, NORMAL = 1, HARD = 2 };
enum { STATION = 0, HAND = 1, BOSS = 2, REPLAY = 3 };
typedef struct {
    int x, y, w, h;
    Action action;
    int value;
} Button;
typedef struct {
    Scene scene, drawer, from, garage_from, record_from, gallery_from;
    Mode garage_mode;
    int garage_order, garage_region;
    Mode mode;
    int age, time, accum, region, order, page, chapter, car, paint, rotation, spin, radio;
    int held, pressed, focus, primary, count;
    Button buttons[40];
    int step, act, photo, toast, section, reading, move_x, move_y;
    int stars, reward, record, cleared, unlock, secret, medal;
    int relay, relay_score, relay_bonus, relay_car, relay_pick[6], relay_total;
    bool failed, dirty, radio_paused, hidden, keyboard, freeze;
    char note[108];
    Scene radio_from;
    bool theme_ride;
} View;
extern View v;
extern const char *const region_names[DISTRICTS], *const bylines[DISTRICTS], *const names[8];
extern const char *const car_names[CARS], *const gifts[CARS], *const tricks[CARS];
extern const char *const tracks[SONGS];
static inline int bit(int key) {
    return 1 << key;
}
static inline bool key_down(int k) {
    return (v.held & bit(k)) != 0;
}
static inline bool key_tap(int k) {
    return (v.pressed & bit(k)) != 0;
}
static inline int unlocked(void) {
    return min(save.cleared / 6, 6);
}
static inline int total_stars(void) {
    int n = 0;
    FOR (i, ORDERS + REMIX) n += save.stars[i];
    return n;
}
static inline int seals(void) {
    int n = 0;
    FOR (i, 6) n += save.quests[i] >= 3;
    return n;
}
static inline bool live_drive(void) {
    return v.scene == DRIVE || v.scene == TOWN;
}
void clear_input(void);
void key_event(int code, bool down);
void touch(int slot, int action, int x, int y);
void show(Scene scene);
void action(Action a, int value);
void tick(int dt);
void draw(void);
void pause_game(void);
void message(const char *s);
void on_track_end(int id);
void ui_render(void);
void start_order(int id, Mode mode);
void start_race(void);
void finish_race(void);
int supply(int slot);
void begin_story(int act);
void story_render(void);
void story_next(bool skip);
void visit_town(void);
void rush_begin(void);
bool rushing(void);
void town_draw(void);
void town_step(void);
void town_event(int next);
void render_note(void);
void hub(void);
void save_clock(char *s, int n, int cs);
int zone_of(int order);
int local_id(int order);
int next_order(void);
int duration(int id);
void film_event(int type);
void focus(Action a, int value);
void hit(int x, int y, int w, int h, Action a, int value);
void button(int x, int y, int w, int h, const char *label, Ink c, Action a, int value);
void header(const char *s, const char *tag);
void footer(const char *s);
void sticker(int x, int y, const char *s, Ink c);
void edge_buttons(int y, Action a);
void strip(int y, int h);
void draw_stars(int x, int y, int n, int r);
void wallet(int x, int y);
void paper(int x, int y, int w, int h);
void stamp(int x, int y, int d, int r);

bool print_open(int id);
void read_story(void);
void play_ending(int which, bool reading);
int paint_price(int index);
int gear_price(int id);
bool in_minigame(void);
void local_success(void);
void local_update(void);
int local_theme(void);
void town_sky(void);
void town_view(void);
bool town_postcard(void);
void illustration(int id, bool last);
