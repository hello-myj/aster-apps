#include "road.h"

static void race_bar(void) {
    // Paper dispatch label, narrow progress tape and instrument clock.
    char n[80];
    plate(-9, 6, 161, 50, 11, BLACK);
    plate(-9, 3, 159, 50, 11, INK);
    box(0, 3, 6, 50, RED);
    if (v.mode == MARATHON)
        format(n, "接力  %02d", v.relay + 1);
    else if (v.mode == CRUISE)
        format(n, "试车  %s", car_names[r.car]);
    else
        format(n, "%d-%d   %s", r.region + 1, local_id(r.id) + 1, region_names[r.region]);
    text(12, 7, M, WHITE, n);
    int value = task_value(r.task);
    if (r.task == CLOCK)
        format(n, "剩余  %d m", max(0, r.end - (int)r.z));
    else if (r.task == VS) {
        int diff = nearest(r.z - r.foe_z);
        format(n, "%s  %d m", diff < 0 ? "落后" : "领先", mag(diff));
    } else if (r.task == SPRINT)
        format(n, "补时门  %d", r.clocks);
    else if (r.task == PATROL || r.task == CARE)
        format(n, "碰撞  %d / %d", r.hurt, r.goal);
    else {
        static const char *const tag[] = {"", "信件", "漂移", "", "蓝门", "", "飞跃", "超车", "借风"};
        format(n, "%s  %d / %d%s", tag[r.task], value, r.goal, r.task == TRAIL ? " 秒" : "");
    }
    text(12, 30, S, r.task == VS && value == 0 ? SUN : MINT, n);

    plate(306, 3, 123, 50, 11, INK);
    int cs = v.mode == CRUISE ? r.centis : max(0, race_time());
    save_clock(n, sizeof n, cs);
    bool low_time = v.mode != CRUISE && cs < 800;
    char phase[28];
    if (r.segments > 1)
        format(phase, "第 %d/%d 段", r.sector + 1, r.segments);
    else
        format(phase, "%s", v.mode == CRUISE ? "试车计时" : "倒计时");
    center(368, 6, S, low_time ? CORAL : CLOUD, phase);
    center(367, 23, M, low_time ? CORAL : LEMON, n);
    plate(425, 3, 60, 50, 10, INK);
    if (v.scene == FILM)
        center(454, 18, S, MINT, "REC");
    else {
        box(447, 17, 6, 22, WHITE);
        box(458, 17, 6, 22, WHITE);
    }
    int w = 134, p = clamp((int)(w * r.z / r.end), 0, w);
    plate(154, 6, 154, 29, 6, NIGHT);
    box(164, 16, w, 8, GREY);
    box(164, 16, p, 8, MINT);
    checkers(292, 11, 10, 18, 4, INK, WHITE);
    if (r.task == VS) {
        int f = clamp((int)(w * r.foe_z / r.end), 0, w);
        circle(164 + f, 14, 5, INK);
        circle(164 + f, 14, 4, CORAL);
    }
    FOR (i, r.segments - 1) {
        int at = 164 + w * r.stage_end[i] / r.end;
        box(at - 2, 10, 4, 19, INK);
        box(at - 1, 12, 2, 15, i < r.sector ? MINT : SUN);
    }
    mail(164 + p, 21, 7, WHITE, BLUE);
    if (r.segments > 1) {
        int m = max(0, r.stage_end[r.sector] - (int)r.z);
        bool last = r.sector + 1 == r.segments;
        if (!last && m <= 240)
            format(n, "%s  %d m", chrono_lane(r.sector) < 0 ? "左加时" : "右加时", m);
        else
            format(n, "%s  %d m", last ? "终点" : "下站", m);
        plate(154, 29, 151, 24, 5, NIGHT);
        center(229, 32, S, m <= 240 ? SUN : CLOUD, n);
        if (low_time) {
            int wide = clamp(9 - cs / 100, 1, 8);
            for (int k = 0; k < 2; k++) shade(k ? 480 - wide : 0, 55, wide, 338, RED, 20);
        }
    }
}
static void bend_hint(void) {
    int b = r.bend;
    while (b < r.count && (r.arc[b].k == 0 || r.arc[b].end - r.z < 8)) b++;
    if (b >= r.count || r.arc[b].begin - r.z > high(98, r.speed * 2.f)) return;
    int distance = (int)(r.arc[b].begin - r.z), dir = r.arc[b].k < 0 ? -1 : 1;
    bool sharp = absf(r.arc[b].k) > .8f;
    Ink c = distance < 6 ? MINT : sharp ? CORAL : SUN;
    plate(179, 56, 104, 31, 8, INK);
    arrow(195, 71, dir, 9, 4, c);
    if (sharp) arrow(206, 71, dir, 9, 4, c);
    if (distance > 6) {
        char s[30];
        format(s, "%d m", distance);
        center(242, 63, S, c, s);
    } else
        center(243, 63, S, c, sharp ? "急弯" : "入弯");
}
static void speed_digits(int x, int y, int km, Ink c) {
    // Thick seven-segment type with open counters at both 1x and 2x zoom.
    static const unsigned char digits[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    for (int i = 2; i >= 0; --i, km /= 10) {
        int a = x + i * 25, m = digits[km % 10];
        if (m & 1) plate(a + 5, y, 16, 4, 2, c);
        if (m & 2) plate(a + 15, y + 2, 6, 11, 2, c);
        if (m & 4) plate(a + 13, y + 14, 6, 11, 2, c);
        if (m & 8) plate(a + 1, y + 23, 16, 4, 2, c);
        if (m & 16) plate(a, y + 14, 6, 11, 2, c);
        if (m & 32) plate(a + 2, y + 2, 6, 11, 2, c);
        if (m & 64) plate(a + 3, y + 11, 16, 4, 2, c);
    }
}
static void pedals(void) {
    char s[48];
    // All driving controls live below the rear bumper. The whole lower half
    // on either side accepts steering and slide input beyond the drawn keys.
    int y = 398, h = 70;
    FOR (i, 2) {
        int x = 6 + i * 79;
        bool active = key_down(i ? RIGHT : LEFT);
        plate(x, y + 5, 85, h, 13, BLACK);
        plate(x, y, 85, h, 13, active ? MINT : INK);
        plate(x + 4, y + 4, 77, h - 8, 11, active ? MINT : NAVY);
        arrow(x + 42, y + 35, i ? 1 : -1, 16, 7, active ? INK : WHITE);
    }
    bool drift = key_down(DRIFT);
    bool ready = r.energy >= 100 && !r.skill;
    Ink c = r.streak > 7 ? CORAL : r.charge >= 50 ? SUN : r.charge >= 24 ? MINT : drift ? CLOUD : WHITE;
    plate(292, y + 5, 100, h, 13, BLACK);
    plate(292, y, 100, h, 13, RED);
    plate(297, y + 4, 91, h - 9, 11, drift ? 0x8928 : 0xd966);
    center(342, y + 9, L, c, r.charge >= 24 ? "松开" : "漂移");
    plate(310, y + 46, 60, 10, 3, INK);
    plate(313, y + 48, 4 + r.charge * 52 / 68, 6, 2, c);
    if (!r.charge) {
        box(332, y + 46, 2, 10, MINT);
        box(353, y + 46, 2, 10, SUN);
    }
    int ix = 389;
    plate(ix, y + 5, 88, h, 13, BLACK);
    plate(ix, y, 88, h, 13, ready ? SUN : INK);
    plate(ix + 4, y + 4, 80, h - 8, 11, ready ? LEMON : r.skill ? PETROL : NIGHT);
    center(ix + 45, y + 11, M, ready ? INK : WHITE, tricks[r.car]);
    if (ready)
        center(ix + 42, y + 38, S, NIGHT, "发动");
    else {
        format(s, "%d%%", r.energy);
        center(ix + 43, y + 34, S, MINT, s);
        box(ix + 15, y + 54, 50, 5, GREY);
        box(ix + 15, y + 54, r.energy / 2, 5, MINT);
    }
    if (ready) sparkle(462, y + 7, 6 + wave(v.time * 2) / 320, WHITE);

    plate(164, 376, 134, 99, 11, BLACK);
    plate(167, 379, 128, 59, 7, r.overheat ? 0x9006 : r.throttle ? 0x09cb : NIGHT);
    speed_digits(181, 390, nearest(r.speed * 3.6f), r.boost ? MINT : r.overheat ? SUN : WHITE);
    int gear = r.speed < 3    ? 0
               : r.speed > 69 ? 6
               : r.speed > 57 ? 5
               : r.speed > 45 ? 4
               : r.speed > 32 ? 3
               : r.speed > 19 ? 2
                              : 1;
    format(s, "%d", gear);
    plate(260, 392, 25, 23, 4, r.throttle ? LEMON : NAVY);
    center(273, 396, S, r.throttle ? INK : WHITE, s);
    text(180, 419, S, MUTE, "km/h");
    right(281, 419, S, r.throttle ? LEMON : WHITE, r.throttle ? "全油门" : "W 油门");
    FOR (i, 12) {
        Ink t = i >= 9 ? RED : i >= 6 ? SUN : MINT;
        plate(180 + i * 9, 381, 10, 5, 3, i * 1000 < r.heat * 12 ? t : GREY);
    }
    plate(166, 441, 120, 26, 5, r.brake ? RED : NAVY);
    center(226, 445, S, r.brake ? WHITE : CLOUD,
           r.overheat ? "断油  /  冷却"
           : r.brake  ? "刹车"
                      : "S  刹车");
    if (r.boost) plate(169, 470, 6 + min(104, r.boost), 3, 2, MINT);
    if (r.overheat || r.heat > 795) {
        plate(188, 350, 87, 24, 5, 0xa886);
        center(231, 354, S, WHITE, r.overheat ? "断油" : "松油！");
    }
}
// Painted strips stay above the drivable road. Slide them as rigid panels
// so they never obscure an incoming gate, the speedometer or the player.
static void flash_driver(int id, int time, bool opponent) {
    int side = opponent ? 1 : -1;
    int age = 60 - time;
    int offset = (save.flags & REDUCE) ? 0 : max(0, max(9 - age, 24 - time)) * 42;
    int x = (opponent ? 125 : 0) + side * offset, y = opponent ? 49 : 79;
    int q = opponent ? x : x + 253;
    box(x, y, 355, 72, INK);
    cut_in(id, opponent ? x + 89 : x, y + 3, 264);
    plate(q - 5, y + 3, 107, 66, 12, INK);
    box(q + 13, y + 28, 64, 2, hue[id]);
    text(q + 16, y + 7, S, hue[id], opponent ? "RIVAL" : names[id]);
    text(q + 15, y + 32, L, WHITE, opponent ? names[id] : tricks[id]);
    span(x, y, 355, hue[id]);
    span(x, y + 71, 355, hue[id]);
    if (!(save.flags & REDUCE)) {
        FOR (i, 4) {
            int f = (age * 24 + 71 * i) % 361;
            span(x + f - 23, y + 4 + (i % 2) * 60, 34, hue[id]);
        }
    }
}
static void calls(void) {
    if (r.ready > 0) {
        int digit = (r.ready + 47) / 48;
        char s[12];
        format(s, "%d", digit);
        int u = 10 + (r.ready % 48) / 15;
        int x = 240 - numwidth(u, s) / 2;
        plate(160, 119, 160, 108, 21, INK);
        plate(166, 124, 148, 98, 19, NAVY);
        checkers(187, 124, 125, 7, 7, WHITE, INK);
        numerals(x, 138, u, WHITE, s);
        plate(82, 231, 316, r.segments > 1 ? 56 : 36, 9, INK);
        char n[80];
        goal_text(n, sizeof n, r.id);
        if (v.mode == MARATHON) format(n, "穿蓝门补时，接力送信");
        if (v.mode == CRUISE) format(n, "自由试车  /  随时暂停返回");
        center(240, 238, M, LEMON, r.ready <= 21 ? "现在按漂移，弹射起跑" : n);
        if (r.segments > 1) {
            format(n, "全程 %d m    /    %d 段限时", r.end, r.segments);
            center(240, 263, S, WHITE, n);
        }
    } else if (r.t < 37 && r.t >= 0) {
        int x = 240 + max(0, r.t - 23) * 18;
        plate(x - 89, 154, 178, 56, 14, SUN);
        center(x, 166, L, INK, "出发！");
    } else if (r.split_fx && r.power <= 14) {
        char line[56];
        format(line, "%s  +%d.%d 秒", r.bonus_gate ? "精准过站" : "通过检查点", r.split_added / 100,
               (r.split_added / 10) % 10);
        int y = 94 - max(0, 10 - r.split_fx);
        plate(122, y, 236, 35, 9, INK);
        center(240, y + 7, M, r.bonus_gate ? SUN : MINT, line);
    } else if (r.announcement && r.power <= 14) {
        int w = width(S, r.call) + 60;
        plate(240 - w / 2, 91, w, 32, 7, INK);
        portrait(r.task == VS && r.warning ? r.rival : 7, 247 - w / 2, 93, 28);
        text(253 - w / 2 + 28, 98, S, WHITE, r.call);
    }
    if (r.power > 14)
        flash_driver(r.car, r.power, 0);
    else if (r.task == VS && r.ready > 85)
        flash_driver(r.rival, r.ready - 84, 1);
    else if (r.combo >= 2 && !r.announcement) {
        char s[36];
        format(s, "× %02d", r.combo);
        plate(365, 69, 123, 41, 8, INK);
        text(379, 77, M, SUN, s);
        int x = 443;
        mail(x, 89, 11, WHITE, RED);
        box(371, 106, r.combo_t * 100 / 175, 3, SUN);
    }
    if (r.ticker) {
        int w = width(S, r.shout) + 29;
        int y = (cockpit() ? 290 : 348) - max(0, 10 - r.ticker);
        int x = player_center() < 259 ? 470 - w : 10;
        plate(x, y, w, 29, 8, INK);
        center(x + w / 2, y + 6, S, r.shout_color, r.shout);
    } else if (r.charge >= 24) {
        int x = player_center();
        Ink c = r.charge >= 50 && r.streak <= 7 ? SUN : MINT;
        plate(x - 54, player_height() - 61, 108, 24, 5, INK);
        center(x, player_height() - 57, S, c, c == SUN ? "金焰！松开" : "松开喷射");
    }
    if (r.task == VS && r.foe_z < r.z - 3) {
        plate(-8, 238, 102, 66, 10, INK);
        portrait(r.rival, 3, 242, 42);
        int d = clamp((int)(r.z - r.foe_z), 0, 80);
        int size = 90 - d * 4 / 5;
        opponent(64 + nearest(r.foe_x * 15), 265, 0, size);
        char distance[26];
        format(distance, "后方 %d m", nearest(r.z - r.foe_z));
        text(4, 285, S, CORAL, distance);
    }
}
void hud(void) {
    if (v.scene == FILM && v.hidden) return;
    race_bar();
    bend_hint();
    if (v.scene == FINISH) {
        checkers(0, 159, 480, 77, 15, INK, WHITE);
        plate(99, 153, 282, 89, 20, r.won ? SUN : RED);
        center(240, 168, L, r.won ? INK : WHITE, r.won ? "投递成功" : "本次未送达");
        center(240, 204, S, r.won ? INK : WHITE, r.won ? "S I G N E D" : "R E T R Y");
    } else if (v.scene == FILM) {
        calls();
        clip_camera();
    } else if (v.scene != PAUSED) {
        calls();
        pedals();
        int delta = shadow_time();
        if (delta != -9999 && r.power <= 14) {
            char lead[64];
            format(lead, "影车  %s%d.%d", delta < 0 ? "+" : "-", mag(delta) / 100, mag(delta) / 10 % 10);
            sticker(8, 61, lead, delta >= 0 ? MINT : RED);
        }
    }
}
