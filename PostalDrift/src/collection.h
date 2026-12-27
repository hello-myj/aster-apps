// City time trials use intersections rather than highway centre lines.
// Any order is legal. The post office receives the last bag.
static const uint8_t collection_stops[6][7] = {{23, 14, 1, 10},       {20, 5, 2, 14, 18},
                                               {3, 0, 21, 19, 12},    {22, 8, 10, 4, 16, 0},
                                               {9, 20, 23, 11, 2, 4}, {24, 15, 11, 2, 0, 9, 18}};
static const int quick[] = {2300, 2670, 2700, 2930, 3270, 3500};
static int px(int i) {
    return (u.route[i] % 5) * TILE;
}
static int py(int i) {
    return (u.route[i] / 5) * TILE;
}
bool rushing(void) {
    return u.rush != 0;
}
void rush_begin(void) {
    visit_town();
    u.rush = 1;
    u.quota = 4 + (u.d + 1) / 2;
    FOR (i, u.quota) u.route[i] = collection_stops[u.d][i];
    int home = stops[u.d][0];
    u.gx = home % 4 * TILE + 90;
    u.gy = (home / 4 + 1) * TILE;
    music(15);
}
static void collect_tick(void) {
    int time = ((u.frame - 90) * 100 + 30) / 60;
    u.time = time;
    if (u.picked < u.quota) {
        FOR (i, u.quota) {
            if (u.stop_mask & bit(i)) continue;
            if (absf(u.x - px(i)) < 53 && absf(u.y - py(i)) < 53) {
                u.picked++;
                u.stop_mask |= bit(i);
                u.clock = 50;
                play_fx(FX_MAIL, 55700 + u.picked * 5900, 41000);
                break;
            }
        }
    }
    if (u.clock) u.clock--;
    bool arrived = u.picked == u.quota && absf(u.x - u.gx) < 59 && absf(u.y - u.gy) < 54;
    if (!arrived && time < 6000) return;
    u.rank = arrived ? time <= quick[u.d] ? 3 : time <= quick[u.d] + 800 ? 2 : 1 : 0;
    if (arrived) {
        int old = save.collection[u.d];
        u.new_best = !old || time < old;
        if (u.new_best) save.collection[u.d] = time;
        u.prize = (old ? 4 : 25) + u.rank * 8;
        save.credit = min(999999, save.credit + u.prize);
        store();
    }
    show(LOCAL);
    cue(arrived ? FX_WIN : FX_LOSE);
}
static void collect_radar(int a, int b) {
    if (u.picked < u.quota) {
        FOR (i, u.quota)
            if (!(u.stop_mask & bit(i))) {
                int x = a + 89 * px(i) / EDGE, y = b + 89 * py(i) / EDGE;
                circle(x, y, 6, INK);
                circle(x, y, 4, SUN);
            }
    }
    int home_x = a + u.gx * 89 / EDGE, home_y = b + u.gy * 89 / EDGE;
    mail(home_x, home_y, 7, u.picked == u.quota ? SUN : PAPER, RED);
}
static void collect_signs(bool markers) {
    int up = wave(v.time) / 180;
    if (u.picked < u.quota) {
        FOR (i, u.quota)
            if (!(u.stop_mask & bit(i))) {
                int x = tx(px(i)), y = ty(py(i));
                if (x < -44 || x >= 524 || y < 0 || y > 547) continue;
                if (markers) {
                    mail(x, y - 14 + up, 16, PAPER, INK);
                    star(x + 11, y - 21 + up, 8, RED);
                    continue;
                }
                oval(x, y, 39, 19, NAVY);
                oval(x, y, 37, 16, SUN);
                oval(x, y, 33, 13, asphalt[u.d]);
            }
    } else {
        int x = tx(u.gx), y = ty(u.gy);
        if (markers) {
            mail(x, y - 54 + up, 21, RED, PAPER);
            return;
        }
        oval(x, y, 54, 25, NAVY);
        oval(x, y, 50, 23, SUN);
        oval(x, y, 44, 19, asphalt[u.d]);
    }
}
static void collect_status(void) {
    char s[48];
    save_clock(s, sizeof s, 6000 - u.time);
    plate(227, 6, 185, 45, 8, INK);
    text(239, 18, S, CLOUD, "余时");
    right(399, 13, L, u.time > 4800 ? CORAL : SUN, s);
    if (u.frame <= 90) {
        plate(81, 253, 318, 83, 11, INK);
        center(240, 267, M, SUN, "60 秒，把信带回邮局！");
        center(240, 300, S, WHITE, "任意顺序驶过黄点，再回到红色信封");
    } else if (u.picked >= u.quota) {
        plate(151, 70, 186, 33, 6, INK);
        center(244, 77, M, SUN, "收齐了！返回邮局");
    } else if (u.clock) {
        plate(167, 71, 148, 28, 6, INK);
        center(240, 77, S, MINT, "已装入邮袋");
    }
}
static void collect_end(void) {
    char time[24], s[88];
    shade(0, 0, 480, 480, INK, 20);
    paper(23, 70, 434, 316);
    text(45, 103, L, NAVY, u.rank ? u.new_best ? "环城新纪录" : "全部收齐" : "下一趟再来！");
    draw_stars(351, 118, u.rank, 17);
    save_clock(time, sizeof time, u.time);
    format(s, "用时   %s     收信   %d / %d", time, u.picked, u.quota);
    text(45, 165, M, NIGHT, s);
    save_clock(time, sizeof time, quick[u.d]);
    format(s, "三星   %s     邮币   +%d", time, u.prize);
    text(45, 205, M, PETROL, s);
    if (!u.rank) {
        wrap(45, 246, 380, 23, S, GREY,
             u.picked < u.quota ? "按住空格提速。用小地图找黄点，选择能一路直开的顺序。"
                                : "收完信要返回出发时的邮局。红色信封在小地图上一直可见。");
    } else
        text(45, 251, S, GREY, "信都送到了。换条路，试试能不能再快点。");
    button(42, 312, 180, 49, "换一座镇", NAVY, RETURN, 0);
    button(225, 309, 211, 52, "再收一趟", SUN, RETAKE, 0);
    focus(RETAKE, 0);
}
