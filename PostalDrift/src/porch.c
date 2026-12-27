#include "game.h"
// Short diversions at the third stop of each neighborhood. All can be
// replayed at the post office. No timer writes to persistent progress.
typedef struct {
    int d, step, mask, cue, last, hit, flavor, retry;
} Visit;
static Visit q;
static const int weight[5] = {2, 3, 5, 7, 9};
static const int tone_order[][4] = {{0, 2, 1, 0}, {2, 0, 1, 2}, {1, 0, 2, 1}};
static const int switches[] = {3, 7, 14, 12};
static const int sky_marks[][2] = {{110, 235}, {170, 162}, {265, 200}, {232, 285}, {341, 301}, {396, 212}};
static const char *const label[] = {"灯塔来电", "一筐正好", "听山回信", "跟上电波", "缆车信号", "星空邮路"};
static const char *const goal[] = {
    "光束扫到渔船时按下灯键，连发三次。",     "选三筐橘子凑成 14 斤。再点一次可放回。",
    "看亮灯，听哨音，按原来的顺序敲四下。",   "音符落在黄线时打拍子，八拍中接住五拍。",
    "开关会翻转相邻的灯。让四盏灯全部亮起。", "照数字顺序依次点亮六颗星，连成一条邮路。"};
void minigame_init(int d) {
    if (d == 2 || d == 3) music(-1);
    q = (Visit){.d = d, .last = -1000, .cue = -1, .flavor = (v.time / 100) % 3, .mask = d == 4 ? 10 : 0};
}
static int ship(int i) {
    return (int[]){132, 341, 210}[i % 3];
}
static int beam(void) {
    return 240 + wave(v.age * 2 / 3) * 165 / 1024;
}
static int weigh(void) {
    int sum = 0;
    FOR (i, 5)
        if (q.mask & bit(i)) sum += weight[i];
    return sum;
}
static int beats(int i) {
    return 1620 + 620 * i;
}
static void note(int n) {
    play_fx(FX_CHIME, 54000 + n * 14400, 42000);
}
void minigame_press(int n) {
    switch (q.d) {
        case 0:
            if (v.age - q.last < 330) return;
            q.last = v.age;
            if (mag(beam() - ship(q.step)) < 36) {
                q.step++;
                note(q.step);
                q.hit = 1;
                if (q.step == 3) local_success();
            } else {
                cue(FX_ERR);
                q.hit = -1;
            }
            break;
        case 1:
            if ((unsigned)n >= 5) return;
            if (q.mask & bit(n)) {
                q.mask ^= bit(n);
                q.step--;
            } else if (q.step < 3) {
                q.mask |= bit(n);
                q.step++;
            } else {
                cue(FX_ERR);
                return;
            }
            note(n);
            if (q.step == 3 && weigh() == 14) local_success();
            break;
        case 2:
            if (n == 3) {
                v.age = 0;
                q.step = 0;
                q.cue = -1;
                return;
            }
            if ((unsigned)n >= 3 || v.age < 3000) return;
            note(n);
            if (n == tone_order[q.flavor][q.step]) {
                if (++q.step == 4) local_success();
            } else {
                q.step = 0;
                q.cue = -1;
                v.age = 0;
                cue(FX_ERR);
            }
            break;
        case 3:
            if (v.age > 6820) {
                minigame_init(3);
                v.age = 0;
                return;
            }
            FOR (i, 8)
                if (!(q.mask & bit(i)) && mag(v.age - beats(i)) <= 187) {
                    q.mask |= bit(i);
                    note(i % 3);
                    q.last = v.age;
                    if (++q.step == 5) local_success();
                    return;
                }
            cue(FX_ERR);
            break;
        case 4:
            if ((unsigned)n >= 4) return;
            q.mask ^= switches[n];
            note(n);
            if (q.mask == 15) local_success();
            break;
        case 5:
            if (n == q.step) {
                note(n % 4);
                if (++q.step == 6) local_success();
            } else
                cue(FX_ERR);
            break;
    }
}
void local_update(void) {
    if (q.d == 2 && v.age >= 400 && v.age < 3000) {
        int i = (v.age - 400) / 650;
        if (q.cue != i) {
            q.cue = i;
            note(tone_order[q.flavor][i]);
        }
    } else if (q.d == 3) {
        int i = (v.age - 380) / 620;
        if (v.age >= 380 && i <= 9 && q.cue != i) {
            q.cue = i;
            play_fx(FX_TAP, 76000, 21000);
        }
    }
}
static void light(void) {
    int x = beam(), boat = ship(q.step);
    box(0, 221, 480, 93, 0x1376);
    FOR (i, 13) span(11 + ((i * 47 + v.time / 43) % 425), 232 + (i * 33) % 76, 36, 0x5dfd);
    object(6, 243, 230, 113, false);
    for (int y = 0; y < 95; y++) {
        int xx = 241 + (x - 241) * y / 95;
        span(xx - 3 - y / 3, 154 + y, 6 + 2 * y / 3, tone(LEMON, WHITE, 10));
    }
    object(7, boat, 265, 96, false);
    bool ok = mag(x - boat) < 36;
    FOR (i, 3) circle(210 + i * 30, 294, 8, i < q.step ? SUN : INK);
    button(118, 349, 244, 57, v.age - q.last < 300 ? q.hit > 0 ? "收到" : "再等一等" : "发出灯号",
           ok ? SUN : BLUE, INTERACT, 0);
    focus(INTERACT, 0);
}
static void oranges(void) {
    char n[40];
    format(n, "%d   /   14 斤", weigh());
    center(240, 149, L, q.step == 3 ? CORAL : LEMON, n);
    FOR (i, 5) {
        int x = 21 + i * 89, up = q.mask & bit(i), y = 235 - up * 26;
        object(10, x + 41, y + 70, 98, false);
        format(n, "%d 斤", weight[i]);
        button(x, y + 79, 85, 47, n, up ? MINT : NAVY, INTERACT, i);
    }
    if (q.step == 3) center(240, 399, M, SUN, "换一筐试试");
    focus(INTERACT, 0);
}
static void echo(void) {
    bool demo = v.age < 3000;
    int at =
        demo && v.age >= 400 && (v.age - 400) % 650 < 450 ? tone_order[q.flavor][(v.age - 400) / 650] : -1;
    center(240, 157, L, WHITE, demo ? "听一遍" : "轮到你了");
    FOR (i, 4) circle(195 + i * 30, 216, 8, i < q.step ? MINT : GREY);
    const char *const keys[] = {"低", "中", "高"};
    FOR (i, 3) {
        int y = 260 - i * 14;
        button(42 + i * 132, y, 128, 70, keys[i], at == i ? SUN : NAVY, INTERACT, i);
    }
    button(151, 370, 178, 42, "重听", PETROL, INTERACT, 3);
    focus(INTERACT, 0);
}
static void rhythm(void) {
    box(62, 159, 356, 157, NIGHT);
    box(215, 173, 50, 130, 0x8365);
    box(238, 161, 5, 154, SUN);
    for (int i = 0; i < 8; i++) {
        int x = 240 + (beats(i) - v.age) * 135 / 1000;
        if (x > 74 && x < 408 && !(q.mask & bit(i))) {
            circle(x, 237, 14, INK);
            circle(x, 237, 11, i % 2 ? MINT : PINK);
            star(x, 237, 7, INK);
        }
        circle(128 + i * 32, 331, 7, q.mask & bit(i) ? MINT : GREY);
    }
    button(109, 367, 262, 52,
           v.age > 6820           ? "重播"
           : v.age - q.last < 200 ? "接住了！"
                                  : "打拍子",
           SUN, INTERACT, 0);
    focus(INTERACT, 0);
}
static void cable(void) {
    FOR (i, 4) {
        int x = 90 + 100 * i;
        box(x - 1, 147, 3, 147, GREY);
        box(x - 41, 174, 83, 84, INK);
        object(7, x, 264, 96, false);
        circle(x, 181, 20, INK);
        circle(x, 181, 15, q.mask & bit(i) ? SUN : GREY);
        if (q.mask & bit(i)) sparkle(x, 181, 13, WHITE);
        char s[20];
        format(s, "%d 号", i + 1);
        button(x - 46, 302, 91, 53, s, NAVY, INTERACT, i);
    }
    center(240, 396, S, MINT, "按下某个开关，它自己和左右相邻的灯都会改变。");
    focus(INTERACT, 0);
}
static void sky_map(void) {
    for (int i = 0; i < 48; i++)
        sparkle(20 + (int)(noise(i) % 440), 138 + (int)(noise(i * 7) % 222), 2, WHITE);
    FOR (i, 6) {
        int x = sky_marks[i][0], y = sky_marks[i][1] + 28;
        if (i && i < q.step) line(sky_marks[i - 1][0], sky_marks[i - 1][1] + 28, x, y, 3, SUN);
        circle(x, y, 24, i < q.step ? SUN : BLUE);
        star(x, y, 21, i < q.step ? LEMON : NAVY);
        char s[6];
        format(s, "%d", i + 1);
        center(x, y - 10, M, i < q.step ? INK : WHITE, s);
        hit(x - 31, y - 31, 62, 62, INTERACT, i);
    }
    focus(INTERACT, 0);
}
void minigame_draw(void) {
    shade(0, 0, 480, 480, INK, 23);
    header(label[q.d], "邻里委托");
    center(240, 84, M, WHITE, goal[q.d]);
    switch (q.d) {
        case 0:
            light();
            break;
        case 1:
            oranges();
            break;
        case 2:
            echo();
            break;
        case 3:
            rhythm();
            break;
        case 4:
            cable();
            break;
        case 5:
            sky_map();
            break;
    }
    footer("点左上角或按 Esc 可以稍后再来");
}
