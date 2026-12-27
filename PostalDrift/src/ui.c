#include "road.h"

void hit(int x, int y, int w, int h, Action a, int value) {
    if (v.count < COUNT(v.buttons)) v.buttons[v.count++] = (Button){x, y, w, h, a, value};
}
void focus(Action a, int value) {
    FOR (i, v.count)
        if (v.buttons[i].action == a && v.buttons[i].value == value) v.primary = i;
}
void button(int x, int y, int w, int h, const char *label, Ink c, Action a, int value) {
    int slant = min(10, h / 5);
    bool dark = c == INK || c == NAVY || c == BLUE || c == RED || c == PETROL || c == GREY || c == NIGHT;
    int z = h >= 56 && width(L, label) <= w - 28 ? L : h >= 38 && width(M, label) <= w - 19 ? M : S;
    int th = z == S ? 15 : z == M ? 19 : 25;
    plate(x, y + 4, w, h, slant, BLACK);
    plate(x, y, w, h, slant, c);
    span(x + slant + 3, y + 2, w - slant - 7, tone(c, WHITE, 12));
    if (c == SUN && w >= width(z, label) + 58) {
        arrow(x + w - 23, y + h / 2, 1, 6, 3, INK);
        arrow(x + w - 31, y + h / 2, 1, 6, 3, INK);
        FOR (i, 3) plate(x + 7 + i * 5, y + h - 15, 7, 11, 3, 0xe461);
    }
    center(x + w / 2 - (c == SUN && w >= width(z, label) + 58 ? 4 : 0), y + (h - th) / 2 - 1, z,
           dark ? WHITE : INK, label);
    hit(x, y, w, h + 3, a, value);
}
void draw_stars(int x, int y, int n, int r) {
    FOR (i, 3) {
        int u = x + (i - 1) * (r * 2 + 4);
        star(u - 1, y, r, INK);
        star(u + 1, y, r, INK);
        star(u, y + 1, r + 1, INK);
        star(u, y - 1, r, INK);
        star(u, y, r, i < n ? SUN : GREY);
        if (i < n) span(u - r / 3, y - r / 3, max(1, r / 2), LEMON);
    }
}
void wallet(int x, int y) {
    char n[24];
    format(n, "%d", save.credit);
    int w = max(69, width(M, n) + 38);
    plate(x - w, y, w, 34, 7, INK);
    circle(x - w + 22, y + 17, 11, 0xe4a0);
    circle(x - w + 22, y + 15, 10, SUN);
    star(x - w + 22, y + 15, 6, 0xc3e0);
    right(x - 9, y + 6, M, WHITE, n);
}
void paper(int x, int y, int w, int h) {
    box(x, y + 4, w, h, BLACK);
    box(x, y, w, h, PAPER);
    FOR (i, w / 22) {
        int u = x + i * 22;
        plate(u + 2, y + 1, 10, 5, 3, i % 2 ? RED : BLUE);
    }
}
void sticker(int x, int y, const char *s, Ink c) {
    int w = width(S, s) + 21;
    plate(x, y, w, 25, 5, c);
    center(x + w / 2, y + 4, S, c == SUN || c == PAPER || c == MINT ? INK : WHITE, s);
}
void header(const char *s, const char *tag) {
    plate(-14, 0, 513, 55, 13, INK);
    box(0, 53, 480, 3, RED);
    plate(-10, 0, 72, 53, 12, BLUE);
    arrow(24, 26, -1, 10, 4, WHITE);
    text(72, 12, L, WHITE, s);
    right(462, 18, S, MINT, tag);
    hit(0, 0, 64, 56, RETURN, 0);
}
void footer(const char *s) {
    center(240, 448, S, CLOUD, s);
}
void edge_buttons(int y, Action a) {
    FOR (i, 2) {
        int x = i ? 426 : 5;
        plate(x, y, 48, 55, 7, INK);
        arrow(x + 24, y + 27, i ? 1 : -1, 11, 4, WHITE);
        hit(x - 4, y - 5, 56, 65, a, i ? 1 : -1);
    }
}
void strip(int y, int h) {
    box(0, y, 480, h, NIGHT);
    for (int i = -28; i < 485; i += 38) plate(i, y, 22 + h / 2, h, h / 2, 0x1127);
}
void stamp(int x, int y, int d, int radius) {
    postage(d, x - radius + 1, y - radius + 1, radius * 2 - 2);
}
void render_note(void) {
    const char *s = v.failed    ? "存档写入失败，请检查空间"
                    : art_error ? "资源读取失败，请检查应用包"
                                : v.note;
    int w = min(472, width(S, s) + 37);
    plate(240 - w / 2, 351, w, 38, 8, BLACK);
    center(240, 362, S, SUN, s);
}
static void cover(void) {
    box(0, 0, 480, 480, INK);
    print_at(PIC_COVER, 0, -2, 480, 445);
    if (!(save.flags & REDUCE)) {
        const int shine[][2] = {{109, 42}, {193, 137}, {385, 68}, {338, 224}, {65, 318}, {244, 245}};
        FOR (i, 6) {
            int a = wave(v.time * 2 + i * 163);
            if (a > 549) sparkle(shine[i][0], shine[i][1], (a - 480) / 69, WHITE);
        }
    }
    FOR (j, 480) {
        int y = 421 - j / 28;
        box(j, y, 1, 4, RED);
        box(j, y + 4, 1, 55, INK);
    }
    button(8, 419, 104, 50, "邮局", NAVY, HOME, 0);
    button(112, 410, 255, 59,
           save.cleared == 36 ? "再战终点"
           : save.cleared     ? "继续投递"
                              : "开始投递",
           SUN, BEGIN, 0);
    button(368, 419, 104, 50, "车库", NAVY, SHOP, 0);
    plate(301, 356, 184, 38, 10, INK);
    FOR (i, 4) {
        int h = music_track() == THEME ? 9 + wave(music_time() * 2 + i * 170) / 180 : 5;
        box(319 + 5 * i, 375 - h / 2, 3, h, i < 2 ? MINT : SUN);
    }
    text(348, 366, S, WHITE, "把夏天寄出去");
    arrow(467, 375, 1, 5, 2, SUN);
    hit(304, 353, 176, 44, THEME_PLAYER, 0);
    focus(BEGIN, 0);
}
static void menu_symbol(int x, int y, int kind, Ink c) {
    switch (kind) {
        case 0:
            line(x - 11, y + 5, x + 8, y - 7, 3, c);
            circle(x - 9, y + 5, 5, c);
            circle(x - 9, y + 5, 2, INK);
            circle(x + 8, y - 7, 5, c);
            circle(x + 8, y - 7, 2, NIGHT);
            break;
        case 1:
            box(x - 12, y - 3, 24, 10, c);
            plate(x - 8, y - 9, 16, 8, 4, c);
            box(x - 10, y + 4, 5, 6, c);
            box(x + 5, y + 4, 5, 6, c);
            box(x - 10, y, 6, 3, NIGHT);
            box(x + 4, y, 6, 3, NIGHT);
            break;
        case 2:
            line(x - 12, y - 1, x, y - 11, 4, c);
            line(x, y - 11, x + 12, y - 1, 4, c);
            box(x - 9, y, 18, 10, c);
            box(x - 2, y + 4, 5, 7, NIGHT);
            break;
        case 3:
            star(x, y, 12, c);
            break;
        case 4:
            mail(x, y, 12, c, NIGHT);
            break;
        default:
            box(x - 11, y - 6, 22, 15, c);
            circle(x - 5, y + 1, 5, NIGHT);
            box(x + 2, y - 2, 7, 2, NIGHT);
            line(x - 9, y - 6, x + 7, y - 13, 2, c);
            break;
    }
}
static void base_menu(void) {
    char s[80];
    int d = v.order / 6;
    gradient(0, 480, NAVY, BLACK);
    print_at(PIC_HUB, 0, -21, 480, 320);
    plate(-8, 8, 135, 42, 8, INK);
    arrow(18, 29, -1, 8, 4, WHITE);
    text(38, 17, M, WHITE, "老邮局");
    hit(0, 0, 130, 55, RETURN, 0);
    wallet(362, 12);
    button(368, 9, 105, 38, "设置", NAVY, SETUP, 0);
    plate(-22, 236, 528, 68, 22, NIGHT);
    plate(-8, 234, 364, 68, 18, INK);
    format(s, "邮路 %d-%d   /   %s", d + 1, v.order % 6 + 1, region_names[d]);
    text(18, 241, S, MINT, s);
    text(18, 264, L, WHITE, orders[v.order].name);
    button(288, 241, 186, 53,
           save.cleared == 36 ? "再战终点"
           : save.cleared     ? "继续投递"
                              : "第一封信",
           SUN, BEGIN, 0);
    const char *const labels[] = {"邮路", "车库", "小镇", "挑战", "图册", "电台"};
    const Action actions[] = {BOARD, SHOP, STREET, CHALLENGE, OPEN_ALBUM, RADIO};
    const Ink shades[] = {MINT, SUN, CORAL, SUN, MINT, PINK};
    FOR (i, 6) {
        int x = 9 + i % 3 * 156, y = 313 + i / 3 * 51;
        plate(x, y + 3, 150, 45, 8, BLACK);
        plate(x, y, 150, 45, 8, NAVY);
        menu_symbol(x + 33, y + 23, i, shades[i]);
        text(x + 59, y + 11, M, WHITE, labels[i]);
        arrow(x + 126, y + 22, 1, 5, 2, MUTE);
        hit(x, y, 150, 48, actions[i], 0);
    }
    button(8, 422, 156, 45, "驾驶手册", PETROL, LEARN, 0);
    button(165, 422, 156, 45, "接力快送", RED, GO_RELAY, 0);
    button(322, 422, 150, 45, "里程簿", NIGHT, RECORD, 0);
    focus(BEGIN, 0);
}
static void route_menu(void) {
    int d = v.region, id = v.order;
    const Order *q = orders + id;
    bool extra = v.mode == EXTRA;
    bool open = extra ? save.cleared > 6 * d : id <= save.cleared;
    char n[90];
    box(0, 0, 480, 480, INK);
    horizon(160, 0, 215);
    header(extra ? "邮戳挑战" : "环岛邮路", extra ? "SPECIAL  /  18" : "STORY  /  36");
    shade(0, 133, 480, 82, BLACK, 14);
    plate(61, 119, 238, 72, 14, INK);
    text(82, 130, L, WHITE, region_names[d]);
    format(n, "0%d    %s", d + 1, bylines[d]);
    text(82, 162, S, hue[d + 1], n);
    stamp(360, 112, d, 28);
    button(291, 149, 131, 40, save.best[id] > 0 ? "纪录回放" : "目标详情", PETROL, INFO, 0);
    edge_buttons(120, CHANGE);
    int total = extra ? 3 : 6, l = extra ? ORDERS + d * 3 : d * 6;
    strip(201, 84);
    FOR (i, total) {
        int w = 456 / total, x = 12 + i * w, sel = i + l == id, stars = save.stars[i + l];
        bool available = extra ? open : i + l <= save.cleared;
        plate(x + 1, 212, w - 3, 62, 7, sel ? SUN : available ? NAVY : NIGHT);
        if (!available)
            format(n, "--");
        else if (i == 5 && !extra)
            format(n, "VS");
        else
            format(n, "%02d", i + 1);
        center(x + w / 2, 217, M, sel ? INK : available ? WHITE : GREY, n);
        if (sel) plate(x + w / 2 - 29, 247, 58, 18, 4, INK);
        draw_stars(x + w / 2, 256, stars, 6);
        hit(x, 207, w, 70, PICK, i + l);
    }
    paper(12, 285, 456, 112);
    text(24, 298, L, INK, q->name);
    format(n, "%d 段  /  %d m", orders[id].task == VS ? 4 : 3, length_of(id));
    right(454, 303, M, NAVY, n);
    goal_text(n, sizeof n, id);
    text(25, 335, M, BLUE, n);
    char time[20];
    save_clock(time, sizeof time, race_gold(id));
    format(n, "快送  %s", time);
    right(454, 338, S, NIGHT, n);
    fit(25, 367, 425, S, GREY,
        open    ? lesson[q->task]
        : extra ? "先完成本区第一封来信，即可参与三项挑战。"
                : "沿着邮路完成前一单，就能到达这里。");
    button(9, 413, 135, 51, extra ? "主线" : "挑战", NAVY, extra ? BOARD : CHALLENGE, 0);
    button(146, 413, 119, 51, "车库", PETROL, SHOP, 0);
    button(267, 409, 204, 55, open ? save.stars[id] ? "重跑" : "出车" : "未解锁", open ? SUN : GREY, PLAY,
           0);
    focus(PLAY, 0);
}
static void results(void) {
    char n[100], t[32], s[48];
    bool win = r.won, practice = v.mode == CRUISE;
    Ink accent = win ? SUN : CORAL;
    box(0, 0, 480, 480, INK);
    horizon(155, 0, 200);
    shade(0, 0, 480, 180, NIGHT, 9);
    plate(-12, 13, 271, 53, 12, INK);
    text(14, 25, L, accent,
         practice ? "试车结束"
         : win    ? v.unlock ? "新车入库！" : "投递成功"
                  : "投递未果");
    if (!practice) draw_stars(377, 39, min(v.age / 200 + 1, v.stars), 16);
    int id = v.unlock ? v.unlock : r.car;
    if (v.unlock) car_load(id, 0);
    plate(-30, 158, 565, 37, 42, NIGHT);
    checkers(0, 179, 480, 9, 9, WHITE, INK);
    oval(262, 168, 114, 12, BLACK);
    int arrival = (save.flags & REDUCE) ? 0 : max(0, 420 - v.age);
    vehicle(262 + arrival * arrival / 780, 121, 40, 272, practice ? r.paint : save.paint[id]);
    if (v.unlock) portrait(v.unlock, 22, 79, 92);
    if (win && v.age < 1700 && !(save.flags & REDUCE)) {
        FOR (j, 43) {
            unsigned h = noise((uint32_t)(j + 1));
            int y = ((int)(h % 340) + v.age * (1 + j % 4) / 17) % 340 - 80;
            if (y >= 175 || y < 50) continue;
            int x = (int)(noise(h) % 440) + 20 + wave(j * 173 + v.time) / 90;
            Ink c = hue[j % 7];
            if (j % 3)
                line(x, y, x + wave(v.time + 361 * j) / 208, y + 3, 2, c);
            else
                sparkle(x, y, 5, c);
        }
    }
    if (!practice && win && v.record) sticker(365, 148, "新纪录", SUN);
    strip(188, 40);
    if (v.unlock)
        format(n, "%s 加入   /   %s", names[id], car_names[id]);
    else
        format(n, "%s   /   %s", region_names[r.region], orders[r.id].name);
    center(240, 197, M, WHITE, n);
    paper(12, 230, 456, 166);
    save_clock(s, sizeof s, r.centis);
    save_clock(t, sizeof t, r.gold);
    text(25, 245, M, INK, "用时");
    text(81, 245, M, NAVY, s);
    if (!practice) {
        format(n, "快送  %s", t);
        right(451, 246, M, r.centis <= r.gold ? PETROL : GREY, n);
    } else
        right(451, 246, M, PETROL, "不计入主线");
    format(n, "漂移 %d    超车 %d    收信 %d    碰撞 %d", r.bends, r.passes, r.post, r.hurt);
    center(240, 279, M, INK, n);
    box(27, 311, 427, 1, 0xd657);
    if (!win) {
        if (r.id == 0 && !r.bends)
            format(n, "弯中按住空格，亮蓝后松开，完成一次喷射。");
        else if (r.reason == 1)
            format(n, "第 %d 段超时，直道踩油门，过站压绿色箭头。", r.sector + 1);
        else if (r.reason == 2)
            format(n, "落后 %d 米，试着跟车借风，再开车技。", nearest(r.foe_z - r.z));
        else if (r.reason == 3)
            format(n, "邮包受损，放慢车速或使用车技挡撞。");
        else {
            char goal[56];
            goal_text(goal, sizeof goal, r.id);
            format(n, "%s，本次完成 %d。", goal, task_value(r.task));
        }
    } else if (practice)
        format(n, "%s   /   %s", car_names[r.car], tricks[r.car]);
    else if (v.unlock)
        format(n, "%s车钥匙已收到，可在车库更换。", car_names[id]);
    else if (v.stars == 3)
        format(n, "快送与额外目标全部达成！");
    else if (pass_count())
        format(n, "达到快送时间，就能拿满三颗星。");
    else {
        char goal[60];
        star_text(goal, sizeof goal, r.id);
        format(n, "额外目标    %s", goal);
    }
    fit(26, 323, 422, S, win ? NAVY : RED, n);
    format(n, "%d km/h  ·  %d 连  ·  %d 分", r.fastest, r.best_combo, r.points);
    text(26, 358, S, GREY, n);
    if (!practice) {
        format(n, "邮币 +%d", v.reward);
        right(452, 356, M, PETROL, n);
    }
    button(9, 413, 124, 52, practice ? "车库" : "选关", NAVY, RETURN, 0);
    button(135, 413, 121, 52, practice ? "再试" : "重跑", PETROL, AGAIN, 0);
    button(258, 409, 212, 56,
           practice                                 ? "回车库"
           : !win                                   ? "再来一次"
           : v.mode == EXTRA && local_id(r.id) == 2 ? "挑战单"
           : r.task == VS && v.mode == MAIN         ? "拆信"
                                                    : "下一单",
           SUN, ADVANCE, 0);
    focus(ADVANCE, 0);
}
static void paused(void) {
    if (v.from == TOWN)
        town_draw();
    else
        race_render();
    shade(0, 0, 480, 480, INK, 22);
    paper(59, 58, 362, 355);
    if (v.from == TOWN)
        center(240, 82, L, INK, "靠边休息");
    else {
        text(91, 82, L, INK, "靠边休息");
        button(219, 74, 172, 39, cockpit() ? "镜头 · 驾驶位" : "镜头 · 追尾", PETROL, VOLUME, DASH_CAM);
    }
    button(92, 133, 296, 51, "继续", SUN, RESUME, 0);
    if (v.from == TOWN)
        button(92, 195, 296, 45, "小镇地图", NAVY, QUIT, 0);
    else
        button(92, 195, 296, 45, v.mode == MARATHON ? "重开接力" : "重跑本关", NAVY, AGAIN, 0);
    button(92, 249, 148, 47, "手册", PETROL, LEARN, 0);
    button(240, 249, 148, 47, "设置", NAVY, SETUP, 0);
    button(92, 306, 296, 47,
           v.from == TOWN     ? "返回邮局"
           : v.mode == CRUISE ? "返回车库"
                              : "结束本场",
           RED, v.from == TOWN ? HOME : QUIT, 0);
    center(240, 372, S, GREY, v.from == TOWN ? "ESC   /   继续驾驶" : "C 切镜头     Esc 继续驾驶");
    focus(RESUME, 0);
}
void secondary_menus(void);
void ui_render(void) {
    switch (v.scene) {
        case TITLE:
            cover();
            break;
        case HUB:
            base_menu();
            break;
        case ROUTES:
            route_menu();
            break;
        case RESULT:
            results();
            break;
        case PAUSED:
            paused();
            break;
        default:
            secondary_menus();
            break;
    }
}
