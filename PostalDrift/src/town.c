#include "road.h"
enum { TILE = 228, EDGE = 4 * TILE, TRAIL_LEN = 24, CAR_X = 240, CAR_Y = 236 };
typedef struct {
    float x, y, vx, vy, angle;
    int stage, d, job, stop, gx, gy, frame, near, hint, obscured, rpm, drip;
    int marks[TRAIL_LEN][2];
    int building[16], weather, polaroid;
    int rush, picked, quota, stop_mask, time, route[7], clock, rank, prize, new_best;
} Town;
static Town u;
static const char *const streets[6][3] = {
    {"冰淇淋亭", "白墙红瓦", "灯塔下"}, {"橘子摊", "老谷仓", "风车坡"},   {"山茶铺", "木屋旅馆", "水车旁"},
    {"拉面摊", "蓝灯公寓", "广播塔"},   {"可可店", "山脚木屋", "缆车站"}, {"星图书摊", "测候站", "天文台"}};
static const char *const letters[6][3] = {
    {"冰淇淋化了，船票还在。拿这张票可以免费搭第一班渡轮。",
     "船长刚搬家，我还以为寄不到了。看，他把门也漆成了船的颜色。", "收件人住在对岸，灯塔就是他的门铃。"},
    {"别捏信封，里面是外公留给我的第一颗橘子籽。", "他以前把最甜的那筐藏在这里，贴上酸字，骗我不要偷吃。",
     "新果秤的砝码寄到了。来，帮我把这份礼物称准。"},
    {"那年护林队就地取材，拿竹子削了三支哨子。", "雨一下，河水涨得比人走得快。两岸的人靠哨声报平安。",
     "把刚才听到的三个音还给山谷吧。"},
    {"每个夜班司机都有专座。靠窗第二桌，能看见远方的车灯。",
     "这张点歌单是整栋楼的，连灯坏了的七楼都签了名。", "调音器总慢半拍。赶在直播前，帮我跟一遍节奏！"},
    {"冻得印章都盖不上字了。来，先隔着杯子暖暖手。", "这份登山名册上，有我第一天值班时写错的日期。",
     "缆车可以出发了。把站台上方的四盏灯都点亮。"},
    {"这些星图原先一毛一张。盖过环岛邮戳的，能换半根冰棒。",
     "这是小满那年留在站里的蜡笔。她画的路和星星一模一样。", "沿着她标下来的数字，把夜空里这条路走完吧。"}};
static const char *const titles[] = {"灯塔来电", "一筐正好", "听山回信",
                                     "跟上电波", "缆车信号", "星空邮路"};
static const uint8_t stops[6][4] = {{12, 14, 2, 4}, {13, 1, 11, 6}, {8, 4, 15, 2},
                                    {14, 6, 0, 11}, {9, 15, 4, 3},  {12, 3, 8, 6}};
static const Ink green[] = {0x864c, 0xcd04, 0x3d0f, 0x2211, 0xd73f, 0xd426};
static const Ink asphalt[] = {0x6370, 0x832c, 0x534e, 0x196f, 0x6517, 0x7b8d};
static const Ink deep[] = {0x249e, 0xb38a, 0x140d, 0x10ac, 0x6d5b, 0xac0f};
static int tx(int x) {
    return x - nearest(u.x) + CAR_X;
}
static int ty(int y) {
    return CAR_Y + nearest((y - u.y) * .78f);
}
static void target(void) {
    u.job = save.quests[u.d];
    u.stop = stops[u.d][u.job < 3 ? u.job + 1 : 0];
    u.gx = (u.stop % 4) * TILE + 114;
    u.gy = (u.stop / 4 + 1) * TILE - 13;
    u.near = 0;
}
#include "neighborhood.h"
#include "collection.h"
static void town_weather(void) {
    if (save.flags & REDUCE) return;
    int type = sky_mode();
    if (type != 2 && type != 3 && u.d != 5) return;
    FOR (i, 40) {
        int y = (31 * i + v.time / (type == 2 ? 3 : 19)) % 486;
        int x = (i * 77 + wave(v.time / 3 + i * 313) / 64 + 500) % 480;
        if (type == 2)
            line(x, y, x - 3, y + 7, 1, 0x83fe);
        else if (type == 3)
            circle(x, y, i & 1 ? 2 : 1, WHITE);
        else
            line(x, y, x - 4, y + 2, 2, 0xfc85);
    }
}
void visit_town(void) {
    int d = v.region;
    u = (Town){.d = d, .angle = 16, .hint = 250};
    FOR (i, 16) u.building[i] = (i * 3 + d) % 5 == 0 ? 1 : ((i + d) % 3 ? 0 : 3);
    u.building[stops[d][0]] = 11;
    u.building[stops[d][1]] = 5;
    u.building[stops[d][2]] = 4;
    u.building[stops[d][3]] = 6;
    int home = stops[d][0];
    u.x = home % 4 * TILE + 72;
    u.y = (home / 4 + 1) * TILE;
    target();
    world_load(d);
    car_load(save.car, 1);
    show(TOWN);
}
// Ground footprint of a 96 px car in the 53-degree sprite bank. Round off
// the corners: the body projects to a long, narrow rectangle on a straight
// road, then needs extra side clearance as it turns through a junction.
typedef struct {
    float s, c, half_length;
} Chassis;
static Chassis chassis(void) {
    int a = nearest(u.angle) * 16;
    float s = wave(a) / 1024.f, c = wave(a + 256) / 1024.f;
    // Normalize the slightly noncircular animation sine for diagonal poses.
    float scale = (3 - s * s - c * c) * .5f;
    const float half_length[CARS] = {35, 35, 35, 36, 37, 36, 38};
    return (Chassis){s * scale, c * scale, half_length[save.car]};
}

static void integrate(void) {
    Chassis h = chassis();
    float sn = absf(h.s), cs = absf(h.c);
    float rx = 9 + (h.half_length - 9) * sn + 8 * cs;
    float ry = 9 + (h.half_length - 9) * cs + 8 * sn;
    float x = limit(u.x + u.vx, rx - 53, EDGE + 53 - rx);
    float y = limit(u.y + u.vy, ry - 53, EDGE + 53 - ry);
    // A pose fits if it clears either the horizontal or the vertical street.
    // Resolve only the shallower penetration. This also corrects rotation
    // beside a curb and keeps the remaining motion parallel to its edge.
    float dx = x - nearest(x / TILE) * TILE, dy = y - nearest(y / TILE) * TILE;
    float across = absf(dx) + rx - 40, along = absf(dy) + ry - 40;
    if (across > 0 && along > 0) {
        // If the nose meets a curb while turning inside a junction, guide
        // the wheels into the available lane instead of snagging a corner.
        if (absf(dx) < 40 && absf(dy) < 40) {
            if (sn > .96f && u.vx * dx > 0 && along < 15) {
                float nudge = low(along, 2.f);
                y += dy < 0 ? nudge : -nudge;
                along -= nudge;
            } else if (cs > .96f && u.vy * dy > 0 && across < 15) {
                float nudge = low(across, 2.f);
                x += dx < 0 ? nudge : -nudge;
                across -= nudge;
            }
        }
        if (across > 0 && along > 0 && across < along)
            x += dx < 0 ? across : -across;
        else if (across > 0 && along > 0)
            y += dy < 0 ? along : -along;
    }
    if (absf(x - (u.x + u.vx)) > .001f) u.vx = 0;
    if (absf(y - (u.y + u.vy)) > .001f) u.vy = 0;
    u.x = x;
    u.y = y;
}

static void contact_shadow(void) {
    // The two tires and bumpers pivot around the contact point. A sideways
    // drop shadow on a north-bound car reads as a floating disk.
    Chassis h = chassis();
    for (int y = -30; y <= 30; y++) {
        float z = y / .78f;
        Ink *p = pixel(CAR_X - 40 + 2, CAR_Y + y + 2);
        for (int x = -40; x <= 40; x++, p++) {
            float side = x * h.c + z * h.s;
            float tip = high(0, absf(x * h.s - z * h.c) - (h.half_length - 18));
            float d2 = tip * tip + side * side;
            if (d2 < 361) *p = tone(*p, BLACK, d2 < 256 ? 23 : d2 < 324 ? 14 : 7);
        }
    }
}

static int heading(int dx, int dy) {
    int best = -10000000, h = 0;
    FOR (i, 64) {
        int dot = wave(16 * i) * dx - wave(16 * i + 256) * dy;
        if (dot > best) {
            best = dot;
            h = i;
        }
    }
    return h;
}
static void arrival(void);
int local_theme(void) {
    if (u.rush) return 15;
    if(save.cassette&&!(save.cassette-1==THEME&&(save.flags&NO_VOCALS)))return save.cassette-1;
    return u.weather == 2 ? 16 : 18 + u.d;
}
void town_sky(void) {
    u.weather = (u.weather + 1) % 4;
    music(local_theme());
    cue(FX_TAP);
}
void town_view(void) {
    u.polaroid = !u.polaroid;
    cue(FX_CHIME);
}
void town_step(void) {
    u.frame++;
    if (u.rush && u.frame <= 90) {
        if (u.frame == 1 || u.frame == 46) cue(FX_COUNTIN);
        if (u.frame == 90) cue(FX_GO);
        return;
    }
    int x = key_down(RIGHT) - key_down(LEFT), y = key_down(DOWN) - key_down(UP);
    int dx = v.move_x, dy = v.move_y;
    if (max(mag(dx), mag(dy)) < 9) {
        dx = x * 60;
        dy = y * 60;
    }
    bool rolling = dx || dy;
    float throttle = 1;
    if (rolling) {
        int dir = heading(dx, dy);
        float delta = dir - u.angle;
        if (delta > 32) delta -= 64;
        if (delta < -32) delta += 64;
        // A U-turn should pivot first, not drive the nose into the far curb.
        throttle = limit((20 - absf(delta)) * .1f, 0, 1);
        u.angle += limit(delta, -2.6f, 2.6f);
        if (u.angle >= 64) u.angle -= 64;
        if (u.angle < 0) u.angle += 64;
    }
    bool dash = key_down(DRIFT) || key_down(POWER);
    float m = rolling ? throttle * limit(max(mag(dx), mag(dy)) / 47.f, .38f, 1) * (dash ? 4.9f : 3.2f) : 0;
    int angle = nearest(u.angle * 16);
    float grip = u.rush && u.d == 4 ? .57f : 1.f;
    u.vx = mix(u.vx, m * wave(angle) / 1024.f, grip * (dash && rolling ? .16f : .32f));
    u.vy = mix(u.vy, -m * wave(angle + 256) / 1024.f, grip * (dash && rolling ? .16f : .32f));
    integrate();
    if (u.rpm) u.rpm--;
    if (rolling && !u.rpm) {
        play_fx(FX_REV, dash ? 89000 : 61600, 12400);
        u.rpm = dash ? 16 : 23;
    }
    int *trail = u.marks[u.frame % TRAIL_LEN];
    trail[0] = nearest(u.x);
    trail[1] = nearest(u.y);
    if (u.hint) u.hint--;
    if (u.rush) {
        collect_tick();
        return;
    }
    int nearby = absf(u.x - u.gx) < 74 && absf(u.y - u.gy) < 64;
    if (nearby && !u.near) cue(FX_CHIME);
    u.near = nearby;
    if (key_tap(NEXT)) town_sky();
    if (key_tap(RETRY)) town_view();
    if (!u.polaroid && nearby && (key_tap(DRIFT) || key_tap(POWER))) arrival();
}
static void city_grid(void) {

    int x0 = tx(-53), x1 = tx(EDGE + 53), y0 = ty(-53), y1 = ty(EDGE + 53);
    if (x0 > -10 || x1 < 490 || y0 > -10 || y1 < 490) ripples(x0, y0, x1, y1);
    box(x0, y0, x1 - x0, y1 - y0, asphalt[u.d]);
    int seed = nearest(u.x) / 29 + 17;
    // Broken aggregate and parking strips move with the road.
    for (int j = nearest(u.y) / 35 - 9; j <= nearest(u.y) / 35 + 10; j++) {
        for (int k = seed - 26; k <= seed - 8; k++) {
            unsigned h = noise((unsigned)(j * 71 + k));
            int x = tx(k * 29 + h % 23), y = ty(j * 35 + (h >> 8) % 30);
            if (x >= x0 + 1 && x < x1 - 10 && y >= y0 && y < y1)
                span(x, y, 2 + (h % 8), tone(asphalt[u.d], h % 2 ? BLACK : WHITE, 3));
        }
    }
    Ink paint = u.d == 3 ? 0x5d1e : 0xfed4;
    for (int j = 0; j <= 4; j++) {
        int a = tx(j * TILE), b = ty(j * TILE);
        FOR (i, 4) {
            int k = tx(i * TILE), w = ty(i * TILE);
            for (int f = 65; f <= 161; f += 33) {
                box(k + f, b - 1, 18, 2, paint);
                box(a - 1, w + f * 78 / 100, 2, 14, paint);
            }
            if ((i + j) % 2) {
                FOR (n, 6) {
                    box(a - 36 + 13 * n, w + 37, 6, 11, CLOUD);
                    box(k + 45, b - 29 + 10 * n, 12, 5, CLOUD);
                }
            }
        }
    }
    street_count = 0;
    FOR (i, 16) block(i);
    place(RAIL, x0 + 3, y0, x1 - x0 - 8, u.d == 3 ? 0x623f : 0x9326);
    place(RAIL, x0 + 3, y1, x1 - x0 - 8, u.d == 3 ? 0x623f : 0x9326);
    place(PLAYER, CAR_X, CAR_Y, nearest(u.angle), save.paint[save.car]);
    road_lights();
    if (u.rush)
        collect_signs(false);
    else if (!u.polaroid) {
        int a = tx(u.gx), b = ty(u.gy);
        oval(a, b, 54, 26, NAVY);
        oval(a, b, 51, 23, SUN);
        oval(a, b, 47, 19, asphalt[u.d]);
    }
    for (int i = 1; i < min(u.frame, TRAIL_LEN); i += 2) {
        int *a = u.marks[(u.frame - i) % TRAIL_LEN];
        int x = tx(a[0]), y = ty(a[1]);
        circle(x, y, 4 - i / 6, tone(MINT, asphalt[u.d], min(31, i * 2)));
    }
    contact_shadow();
    draw_street();
    town_weather();
    if (u.obscured && !u.polaroid) locator();
    // The painted target ring is on the road. Its floating envelope, like
    // the map and controls, must stay readable above all foreground props.
    if (u.rush)
        collect_signs(true);
    else if (!u.polaroid) {
        int a = tx(u.gx), t = ty(u.gy) - 83 + wave(v.time) / 136;
        plate(a - 31, t - 31, 62, 39, 7, INK);
        mail(a, t - 12, 15, SUN, INK);
        FOR (jt, 9) span(a - 9 + jt, t + 8 + jt, 19 - 2 * jt, SUN);
    }
}
static void map(void) {
    int x = 12, y = 64;
    shade(x, y, 109, 109, INK, 28);
    for (int i = 0; i <= 4; i++) {
        box(x + 10 + i * 22, y + 10, 3, 91, MUTE);
        box(x + 10, y + 10 + i * 22, 91, 3, MUTE);
    }
    if (u.rush)
        collect_radar(x + 11, y + 11);
    else {
        int gx = x + 11 + 89 * u.gx / EDGE, gy = y + 11 + 89 * u.gy / EDGE;
        mail(gx, gy, 6, SUN, INK);
    }
    int xx = x + 11 + 89 * nearest(u.x) / EDGE, yy = y + 11 + 89 * nearest(u.y) / EDGE;
    circle(xx, yy, 5, INK);
    circle(xx, yy, 4, MINT);
}
void town_menu(void) {
    char s[60];
    int d = v.region;
    box(0, 0, 480, 480, INK);
    horizon(157, 0, 233);
    header("下班兜风", "FREE DRIVE");
    edge_buttons(133, CHANGE);
    object(11, 242, 253, 165, false);
    stamp(373, 130, d, 32);
    paper(13, 248, 454, 141);
    text(30, 266, L, INK, region_names[d]);
    format(s, "邻里投递   %d / 3", save.quests[d]);
    right(448, 271, M, NAVY, s);
    if (save.quests[d] < 3)
        format(s, "下一站  %s", streets[d][save.quests[d]]);
    else
        format(s, "当地邮戳已收到，回邮局可以重玩。");
    text(30, 313, M, PETROL, s);
    format(s, "专属委托  /  %s", titles[d]);
    text(30, 348, S, GREY, s);
    if (save.collection[d] > 0) {
        char cs[32];
        save_clock(cs, sizeof cs, save.collection[d]);
        format(s, "环城  %s", cs);
        right(445, 348, S, PETROL, s);
    }
    button(13, 406, 174, 53, "环城收信", NAVY, ROUND, 0);
    bool open = d <= unlocked();
    button(191, 402, 278, 57, open ? "进入小镇" : "还未抵达", open ? SUN : GREY, DELIVERY, 0);
    focus(DELIVERY, 0);
}
static void local_draw(void);
void town_draw(void) {
    city_grid();
    if (v.scene == LOCAL) {
        if (u.rush)
            collect_end();
        else
            local_draw();
        return;
    }
    if (u.polaroid) return;
    map();
    char s[86];
    plate(-6, 4, 236, 50, 8, INK);
    if (u.rush)
        format(s, "环城收信    %d / %d", u.picked, u.quota);
    else if (u.job < 3)
        format(s, "%s   /   %s", region_names[u.d], streets[u.d][u.job]);
    else
        format(s, "%s   /   老邮局", region_names[u.d]);
    text(12, 16, M, WHITE, s);
    if (u.rush)
        collect_status();
    else {
        const char *const weather[] = {"本地", "黄昏", "雨夜", "雪天"};
        plate(224, 6, 96, 45, 6, NAVY);
        center(271, 18, M, WHITE, weather[u.weather]);
        wallet(419, 10);
        plate(402, 62, 72, 40, 5, INK);
        center(438, 74, S, WHITE, "全景");
    }
    plate(420, 4, 62, 50, 8, INK);
    box(443, 18, 6, 22, WHITE);
    box(455, 18, 6, 22, WHITE);
    if (!u.rush && u.hint && !u.near) {
        plate(100, 294, 280, 33, 8, INK);
        center(240, 302, S, WHITE, "方向键或拖动，驶向黄色信封");
    }
    int a = 80, b = 400;
    circle(a, b, 61, INK);
    circle(a, b, 56, NAVY);
    arrow(a - 38, b, -1, 8, 3, WHITE);
    arrow(a + 38, b, 1, 8, 3, WHITE);
    line(a - 8, b - 33, a, b - 42, 3, WHITE);
    line(a + 8, b - 33, a, b - 42, 3, WHITE);
    line(a - 8, b + 33, a, b + 42, 3, WHITE);
    line(a + 8, b + 33, a, b + 42, 3, WHITE);
    circle(a + clamp(v.move_x / 2, -30, 30), b + clamp(v.move_y / 2, -30, 30), 18, MINT);
    plate(328, 379, 145, 71, 13, INK);
    plate(333, 383, 135, 62, 12, u.near ? SUN : PETROL);
    center(400, 399, L, u.near ? INK : WHITE, u.near ? u.job < 3 ? "投递" : "重玩" : "加速");
    if (u.near) sticker(180, 277, "按空格或投递", INK);
}
void minigame_init(int d);
void minigame_draw(void);
void minigame_press(int n);
static void arrival(void) {
    u.vx = u.vy = 0;
    u.stage = u.job >= 3 ? 1 : 0;
    show(LOCAL);
    if (u.stage) minigame_init(u.d);
}
bool town_postcard(void) {
    return u.polaroid != 0;
}
void town_event(int next) {
    if (u.rush) {
        if (v.scene == LOCAL) show(PRACTICE);
        return;
    }
    if (v.scene == TOWN) {
        if (u.near) arrival();
        return;
    }
    if (u.stage == 1 && next >= 2) {
        minigame_press(next - 2);
        return;
    }
    if (u.stage == 0 && u.job == 2 && next != 1) {
        u.stage = 1;
        minigame_init(u.d);
        v.age = 0;
        return;
    }
    if ((u.stage == 0 && u.job < 2 && next != 1) || (u.stage == 2 && u.job == 2)) {
        save.quests[u.d]++;
        save.credit = min(999999, save.credit + (u.job == 2 ? 75 : 25));
        if (seals() == 6 && save.cleared == ORDERS) save.endings |= 2;
        store();
        cue(FX_STAMP);
        target();
        u.hint = 50;
        u.stage = 0;
        show(TOWN);
        message(u.job == 3 ? "邮戳入册！纪念品可在车库装备" : "收到 25 枚邮币");
        return;
    }
    u.stage = 0;
    show(TOWN);
}
void local_success(void) {
    if (u.stage != 1) return;
    u.stage = 2;
    music(local_theme());
    cue(FX_UNLOCK);
    v.age = 0;
}
bool in_minigame(void) {
    return v.scene == LOCAL && u.stage == 1;
}
static void local_draw(void) {
    shade(0, 0, 480, 480, INK, 23);
    if (u.stage == 1) {
        minigame_draw();
        return;
    }
    paper(17, 85, 446, 301);
    portrait(u.d + 1, 35, 104, 98);
    text(155, 114, L, NAVY, names[u.d + 1]);
    text(155, 160, M, PETROL, u.stage == 2 ? "收到了！" : streets[u.d][min(u.job, 2)]);
    if (u.stage == 2) {
        stamp(88, 267, u.d, 49);
        wrap(158, 230, 281, 26, M, INK,
             u.job < 3 ? "第三封送到啦！拿上我们的纪念品，下回别忘了回来坐坐。"
                       : "盖得漂亮。这个星期天，再一起跑一趟吧！");
    } else
        wrap(38, 225, 399, 27, M, INK, letters[u.d][u.job]);
    button(107, 318, 267, 49,
           u.stage == 2 ? "收下邮戳"
           : u.job == 2 ? titles[u.d]
                        : "签收  +25",
           SUN, ADVANCE, 0);
    focus(ADVANCE, 0);
}
