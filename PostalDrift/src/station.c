#include "road.h"
#include "theme.h"

static const char *const coats[CARS][4] = {
    {"薄荷汽水", "蜜桃冰", "海军金", "晴空蓝"}, {"赤珊瑚", "柠檬糖", "白焰", "午夜青"},
    {"橘子汽水", "青柚", "番茄红", "香芋冰"},   {"深杉", "沙丘", "枫叶", "极夜"},
    {"霓虹紫", "樱桃糖", "黑曜红", "月光白"},   {"冰川蓝", "蓝闪电", "熔岩", "翡翠冰"},
    {"星海金", "勃艮第", "银月", "松石金"}};
static const Ink chips[CARS][4] = {{0x4ef5, 0xf3b1, 0x2231, 0x4d9f}, {0xf968, 0xff64, 0xef9e, 0x042d},
                                   {0xfe23, 0xbd88, 0xf985, 0xbd3e}, {0x140e, 0xe58b, 0xb163, 0x214c},
                                   {0x8afc, 0xfc36, 0x2107, 0xdf9f}, {0xbeff, 0x2b3e, 0xfa43, 0x3ed5},
                                   {0x11ce, 0x9907, 0xc659, 0x03f2}};
static const char *const gear[] = {"引擎", "轮胎", "电容"};
static const char *const specs[] = {"极速", "起步", "操控"};
static const char *const extra[] = {"满潮", "柑橘", "松脂", "磁带", "雪绒", "星图"};
static const char *const perks[] = {"起步能量 +36", "漂移喷射延长", "挡一次碰撞",
                                    "扩大收信范围", "碰撞减速减轻", "五连后加速"};
int paint_price(int index) {
    return 35 + index * 16;
}
int gear_price(int id) {
    return 45 + save.gear[id] * 55;
}
static void garage_menu(void) {
    int id = v.car, cost = paint_price(v.paint);
    bool locked = id > unlocked(), take = save.owned[id] & bit(v.paint);
    char n[72];
    box(0, 0, 480, 480, INK);
    print_at(PIC_GARAGE, 0, -21, 480, 307);
    header("海风车库", "");
    wallet(466, 9);
    int angle = (v.rotation / 64) & 63;
    int change = mag(wave(angle * 16));
    oval(243, 222, 85 + change / 22, 30, 0x1107);
    vehicle(240, 173, angle, 365, v.paint);
    edge_buttons(130, CHANGE);
    sticker(16, 66, locked ? "可试车" : id == save.car ? "出战中" : "已入库", locked ? INK : SUN);
    format(n, "%02d / 07", id + 1);
    sticker(379, 66, n, INK);
    paper(10, 250, 460, 152);
    box(22, 230, 78, 78, INK);
    portrait(id, 25, 233, 72);
    text(112, 263, L, INK, car_names[id]);
    text(112, 296, S, GREY, names[id]);
    for (int i = 0; i < 3; i++) {
        int y = 262 + i * 19;
        text(254, y, S, NAVY, specs[i]);
        int value = motor_specs[id][i] + (i == 0 ? save.gear[0] * 3 : i == 2 ? save.gear[1] * 2 : 0);
        int k = clamp(value - (i ? 0 : 85), 0, 100);
        box(295, y + 6, 130, 6, 0xcdfe);
        box(295, y + 6, k * 130 / 100, 6, i ? PETROL : RED);
        format(n, "%d", value);
        right(462, y, S, value > motor_specs[id][i] ? PETROL : NAVY, n);
    }
    format(n, "%s  /  %s", tricks[id], gifts[id]);
    fit(24, 324, 430, S, INK, n);
    FOR (j, 4) {
        int x = 25 + 49 * j;
        box(x, 353, 43, 37, v.paint == j ? RED : INK);
        box(x + 4, 357, 35, 29, chips[id][j]);
        if (v.paint == j) {
            star(x + 21, 371, 9, INK);
            star(x + 21, 370, 7, WHITE);
        }
        hit(x - 2, 347, 48, 47, COAT, j);
    }
    if (locked)
        format(n, "赢下%s对决", region_names[id - 1]);
    else if (!take)
        format(n, "%s  ·  %d 邮币", coats[id][v.paint], cost);
    else
        format(n, "涂装   %s", coats[id][v.paint]);
    right(456, 361, M, locked ? GREY : NAVY, n);
    button(8, 414, 123, 50, "改装", NAVY, TUNE, 0);
    button(133, 414, 130, 50, "试车", PETROL, TRIAL, 0);
    button(265, 410, 206, 54,
           locked ? "待解锁"
           : take ? "开走"
                  : "购买并开走",
           locked ? GREY : SUN, BUY, 0);
    if (locked)
        focus(TRIAL, 0);
    else
        focus(BUY, 0);
}
static void tuning(void) {
    char s[60];
    const char *const benefit[] = {"极速 +3 km/h", "转向与喷射", "能量增幅 +10%"};
    gradient(0, 480, 0x144f, INK);
    header("车队改装", "");
    wallet(464, 10);
    FOR (i, 3) {
        int y = 67 + 63 * i, n = save.gear[i];
        paper(12, y, 456, 55);
        text(24, y + 17, M, INK, gear[i]);
        FOR (j, 3) plate(75 + j * 24, y + 21, 23, 17, 5, j < n ? PETROL : 0xb619);
        text(158, y + 20, S, GREY, benefit[i]);
        if (n == 3)
            format(s, "已满级");
        else
            format(s, "升级  %d", gear_price(i));
        button(322, y + 8, 138, 39, s, n == 3 ? GREY : SUN, UPGRADE, i);
    }
    text(16, 263, M, WHITE, "随车纪念品");
    right(463, 266, S, MINT, "小镇第三单赠送   /   选一件");
    FOR (i, 6) {
        int x = 12 + (i % 2) * 230, y = 296 + i / 2 * 50;
        bool open = save.quests[i] >= 3, sel = save.equipped == i + 1;
        plate(x, y, 224, 44, 6, sel ? SUN : open ? NAVY : NIGHT);
        if (open)
            format(s, "%s   %s", extra[i], perks[i]);
        else
            format(s, "%s   %d / 3", region_names[i], save.quests[i]);
        text(x + 16, y + 13, S, sel ? INK : open ? WHITE : MUTE, s);
        if (sel) star(x + 202, y + 22, 8, INK);
        hit(x, y, 224, 46, ACCESSORY, i);
    }
    footer("升级对所有车生效。再点一次纪念品可卸下。");
    focus(UPGRADE, 0);
}
static void setting(void) {
    const char *const keys[] = {"行驶节奏", "背景音乐", "效果音", "引擎与轮胎声", "减少动效", "中文主题曲"};
    const char *const speed[] = {"悠闲", "标准", "竞速"};
    const int bits[] = {0, RADIO_OFF, FX_OFF, MOTOR_OFF, REDUCE, NO_VOCALS};
    box(0, 0, 480, 480, INK);
    header("设置", "OPTIONS");
    FOR (i, 6) {
        int y = 62 + i * 52;
        plate(14, y, 451, 51, 10, NIGHT);
        text(36, y + 14, M, WHITE, keys[i]);
        bool off = (save.flags & bits[i]) != 0;
        button(291, y + 3, 168, 41, i ? (i == 4 ? !off : off) ? "关" : "开" : speed[save.slows],
               i && off ? GREY : MINT, VOLUME, bits[i]);
    }
    text(25, 382, S, CLOUD, "悠闲有转向辅助，竞速要求精准压弯和用油。");
    text(25, 409, S, CLOUD, "中途变更难度，从下一场起生效。");
    button(127, 435, 226, 35, "返回", NAVY, RETURN, 0);
    focus(VOLUME, 0);
}
static const char *const guide[][5] = {
    {"上路", "A、D 转向。自动巡航，直道按 W 或上键深踩油门。触屏点按速度数字。",
     "按 S 或触碰速度表下沿刹车。松油冷却，热量满了会限速。Esc 暂停。",
     "倒数提示时按空格弹射起步。限时通过检查点，走绿色箭头多得时间。",
     "左上看委托，右上看分段时间。按 C 或点进度条切换镜头。"},
    {"漂移", "到弯前会出现箭头。箭头变绿时按住空格、J 或画面上的漂移键。",
     "漂移时要朝弯内修方向。急弯松油，看到出口后回正，反打可修线。",
     "蓝火花亮起松手喷射。金区松开可降温并长喷，蓄太久会失去金焰。",
     "直线一直按漂移会减速。左右切换的连续弯，松开再按能多喷一次。"},
    {"车技与借风", "收信、擦过车流和漂移都会回能。满了按 K 或右下角车技键。",
     "薄荷七号能吸来信和邮币，其他车有各自的绝活。车技发动时能挡碰撞。",
     "跟在前车尾灯后方就能借风加速。借风时按 S，可跟随车速。",
     "转向超车，靠近对方但不撞上，擦肩也能补能量。"},
    {"看路", "白信封是来信。黄色邮币可以改装。青绿色箭头是加速带。",
     "蓝旗间是投递门。橙色箭头是跳台，对准跳台浮空，落地会喷射。",
     "红色叹号是危险。避开路障、积水和冰面，天风岭的横风会推动车子。",
     "分岔路中间的路障不能穿。走左侧拿加速，走右侧多收一封信。"},
    {"如何拿星", "时限内完成目标得一星。比选关页的快送用时更快，再得一星。",
     "收信、飞跃、投递门多完成两个，漂移、超车和借风多完成一个。",
     "对决和易碎件要零碰撞才能拿满星。详情页有每一单的额外目标。",
     "游戏记录最高星数与最短用时。每区第一单送达后开放三项邮戳挑战。"},
    {"下班以后", "赢下对决可换车。车库里拖动汽车旋转，选颜色后点开走。所有车都能试驾。",
     "小镇里用方向键或拖动画面移动，靠近目的地按空格送信。三单可得纪念品。",
     "主线通关后，集齐六件纪念品可以在图册看另一版尾声。",
     "接力快送穿蓝门补时间。途中可选补给，直到时间用完。"},
    {"小镇兜风", "按住空格或加速可以更快穿过街道。地图上的青点是你。",
     "轻点天气或按 Tab 可切换黄昏、雨夜和雪天。按 R 切换全景。",
     "环城收信要开到每个黄点，顺序随你，最后回到红色信封处。",
     "在车载电台点磁带，可把当前乐曲设为所有小镇的兜风配乐。"},
    {"和昨天的你比赛", "在邮路中点任意一单，点右上方的目标详情查看拿星条件。",
     "打破个人纪录后，点纪录回放，可以重看最快的一次。按 Esc 退出。",
     "开启影车，再跑一遍。青色半透明的车是你上一次的最佳路线。",
     "负数代表比影车更快。影车不争抢道具，也不会和你的车碰撞。"}};
static void tutorial(void) {
    char n[48];
    const char *const *page = guide[v.page];
    strip(0, 480);
    header("驾驶手册", "FIELD GUIDE");
    paper(14, 74, 452, 325);
    format(n, "0%d   /   %s", v.page + 1, page[0]);
    text(35, 91, L, NAVY, n);
    int y = 138;
    FOR (i, 4) {
        circle(37, y + 10, 5, i & 1 ? PETROL : RED);
        y = wrap(54, y, 390, 22, M, INK, page[i + 1]) + 9;
    }
    button(9, 415, 133, 48, "上一页", NAVY, CHANGE, -1);
    button(146, 415, 188, 48, "返回", MINT, RETURN, 0);
    button(338, 415, 133, 48, "下一页", SUN, CHANGE, 1);
    focus(CHANGE, 1);
}
static void sing(int ms) {
    int i = 0;
    while (i + 1 < COUNT(song_lines) && ms >= song_lines[i + 1].ms) i++;
    const char *s = song_lines[i].line;
    if (!*s) s = i + 1 < COUNT(song_lines) ? "间奏" : "尾奏";
    if (v.radio_paused) s = "把夏天寄出去";
    center(240, 255, S, MINT, i == 0 ? "中文主题曲   /   SUNSET MIX" : "把夏天寄出去   /   中文主题曲");
    center(240, 280, L, LEMON, s);
    if (!v.radio_paused && i + 1 < COUNT(song_lines)) center(240, 314, S, CLOUD, song_lines[i + 1].line);
}
static void radio_menu(void) {
    int t = v.radio, play = music_time(), len = music_length();
    if (!len) len = duration(t);
    char n[60], time[32], full[32];
    strip(0, 480);
    horizon(172, 17, 227);
    header("车载电台", "");
    button(341, 6, 126, 39, "曲目表", NAVY, MUSIC, 0);
    shade(0, 56, 480, 187, INK, 8);
    box(68, 73, 174, 174, INK);
    box(67, 69, 174, 174, PAPER);
    print_at(PIC_ALBUM, 70, 72, 168, 168);
    hit(68, 72, 167, 168, PHOTO, PIC_ALBUM);
    // The spools share the real playback clock; tape movement follows
    // the file position rather than the menu's animation timer.
    paper(222, 109, 192, 116);
    box(228, 119, 180, 99, INK);
    box(233, 123, 170, 91, 0x1a6e);
    FOR (j, 4) box(233, 129 + 6 * j, 170, 6, j == 0 ? RED : j == 1 ? SUN : j == 2 ? MINT : NAVY);
    box(249, 144, 138, 47, BLACK);
    int frac = clamp(play * 16 / max(1, len), 0, 16);
    FOR (i, 2) {
        int x = i ? 355 : 280;
        circle(x, 167, 15 + (i ? frac : 16 - frac) / 3, 0x39aa);
        circle(x, 167, 13, PAPER);
        circle(x, 167, 9, NIGHT);
        FOR (k, 6) {
            int z = play / 2 + 170 * k;
            box(x + wave(z) * 9 / 1024 - 1, 166 + wave(z + 256) * 9 / 1024, 3, 3, PAPER);
        }
    }
    box(306, 160, 25, 15, 0x3210);
    box(308 + frac, 161, 2, 13, CORAL);
    center(318, 193, S, save.cassette == t + 1 ? MINT : WHITE,
           save.cassette == t + 1 ? "兜风中  /  取消" : "设为兜风配乐");
    hit(222, 109, 192, 116, SLOT, 0);
    edge_buttons(136, CHANGE);
    if (t == THEME)
        sing(play);
    else {
        format(n, "SIDE  %c    /    %02d   OF   %02d", 'A' + t / 8, t + 1, SONGS);
        center(240, 267, S, MINT, n);
        center(240, 294, L, WHITE, tracks[t]);
    }
    save_clock(time, sizeof time, play / 10);
    save_clock(full, sizeof full, len / 10);
    text(31, 343, S, CLOUD, time);
    right(449, 343, S, CLOUD, full);
    box(110, 350, 260, 5, GREY);
    box(110, 350, clamp(260 * play / max(1, len), 0, 260), 5, SUN);
    button(14, 378, 142, 52, "上一曲", NAVY, CHANGE, -1);
    button(158, 378, 164, 52, v.radio_paused ? "播放" : "停止", SUN, PLAY_TRACK, 0);
    button(324, 378, 142, 52, "下一曲", NAVY, CHANGE, 1);
    focus(PLAY_TRACK, 0);
    footer("点封套看原画，点磁带指定兜风配乐");
}
static void tunes(void) {
    const char *const name[] = {"海岸公路", "车手对决", "下班兜风"};
    strip(0, 480);
    header("曲目表", name[v.page]);
    button(174, 7, 175, 38, "中文主题曲", v.radio == THEME ? SUN : PETROL, TRACK, THEME);
    FOR (i, 8) {
        int id = v.page * 8 + i, y = 65 + i * 43;
        bool sel = id == v.radio;
        char n[36];
        plate(12, y + 2, 456, 39, 8, sel ? SUN : i % 2 == 0 ? NAVY : NIGHT);
        format(n, "%02d", id + 1);
        text(32, y + 12, S, sel ? INK : MINT, n);
        text(89, y + 10, M, sel ? INK : WHITE, tracks[id]);
        save_clock(n, sizeof n, duration(id) / 10);
        n[5] = 0;
        right(452, y + 12, S, sel ? INK : CLOUD, n);
        if (save.cassette == id + 1) mail(324, y + 21, 10, sel ? WHITE : SUN, INK);
        hit(14, y, 452, 43, TRACK, id);
    }
    button(12, 419, 138, 43, "上一页", PETROL, CHANGE, -1);
    char s[29];
    format(s, "SIDE   %c", 'A' + v.page);
    button(152, 419, 175, 43, s, NAVY, RETURN, 0);
    button(330, 419, 138, 43, "下一页", PETROL, CHANGE, 1);
    focus(TRACK, v.radio == THEME ? THEME : v.page * 8 + (v.radio / 8 == v.page ? v.radio % 8 : 0));
}
static void album(void) {
    char n[72];
    format(n, "邮戳   %d / 6", seals());
    gradient(0, 480, NAVY, INK);
    header("公路图册", n);
    FOR (i, 6) {
        int x = 11 + i % 3 * 155, y = 68 + i / 3 * 117;
        bool open = print_open(1 + i * 2);
        paper(x, y, 147, 109);
        if (open) {
            portrait(i + 1, x + 5, y + 8, 66);
            if (save.quests[i] >= 3)
                stamp(x + 109, y + 40, i, 26);
            else {
                mail(x + 108, y + 37, 18, WHITE, NAVY);
                format(n, "%d/3", save.quests[i]);
                center(x + 109, y + 57, S, GREY, n);
            }
        } else {
            box(x + 6, y + 8, 135, 65, GREY);
            mail(x + 73, y + 39, 20, CLOUD, INK);
        }
        center(x + 73, y + 80, M, open ? INK : GREY, region_names[i]);
        hit(x, y, 147, 111, PHOTO, i * 2 + 1);
        if (save.quests[i] >= 3) hit(x + 77, y + 7, 66, 72, PHOTO, 18 + i);
    }
    button(11, 306, 147, 48, "封面", BLUE, PHOTO, 0);
    button(163, 306, 153, 48, "旧车库", PETROL, PHOTO, 15);
    button(321, 306, 148, 48, "里程簿", NAVY, RECORD, 0);
    button(10, 371, 228, 51, save.endings & 1 ? "尾声  ·  星期天" : "主线尾声",
           save.endings & 1 ? SUN : GREY, CREDIT, 0);
    button(242, 371, 228, 51, save.endings & 2 ? "尾声  ·  第七站" : "集齐六枚邮戳",
           save.endings & 2 ? MINT : GREY, CREDIT, 1);
    footer("点头像看插画，点邮票读回信。");
    focus(PHOTO, 0);
}
static void postcards(int d) {
    const char *const replies[] = {"鱼鳍画好啦。你下次坐船回来，记得从右舷看。我给它多添了一点薄荷绿。",
                                   "一号车开动了！爸说坐垫硬。我看他分明是舍不得把上面绣的太阳坐瘪。",
                                   "我走到山谷另一边，才知道水车转得这样响。下次换你休假，来这边钓鱼。",
                                   "那段喇叭声被选成了电台的报时音。现在每天七点零七，全城都知道你出门了。",
                                   "手套我补了一圈绒边。要是冷就把右手缩进左袖，记得那是谁教我的吗？",
                                   "第七站没有门牌。以后信封上就画一辆小绿车吧。你的第一位乘客，乔岚。"};
    strip(0, 480);
    if (v.hidden) {
        postage(d, 49, 48, 382);
        return;
    }
    header(region_names[d], "随车回信");
    paper(59, 80, 362, 318);
    postage(d, 81, 104, 130);
    box(225, 107, 1, 125, 0xb638);
    text(244, 116, S, GREY, "寄给");
    text(244, 143, L, NAVY, "夏满");
    box(239, 182, 153, 1, 0xb638);
    text(244, 196, S, GREY, "环岛邮车  07");
    int end = wrap(83, 255, 316, 24, M, INK, replies[d]);
    right(397, max(end + 3, 360), S, PETROL, names[d + 1]);
    edge_buttons(211, CHANGE);
    button(113, 414, 253, 52, "看邮票", SUN, VIEW, 0);
    focus(VIEW, 0);
}
static void gallery(void) {
    int id = v.photo;
    if (id >= 18) {
        postcards(id - 18);
        return;
    }
    box(0, 0, 480, 480, INK);
    const char *s = id == PIC_ALBUM ? "原声封套"
                    : id == 15      ? "海风车库"
                    : id == 16      ? "老邮局"
                    : id == 14      ? "第七站"
                    : id == 13      ? "星期天"
                    : id == 0       ? "弯道邮差"
                                    : region_names[(id - 1) / 2];
    if (id == 0 || id == PIC_ALBUM)
        print_at(id, 0, 0, 480, 480);
    else
        print_at(id, 0, 80, 480, 320);
    if (v.hidden) return;
    header(s, "COLLECTION");
    edge_buttons(213, CHANGE);
    if (id > 0 && id < 15)
        button(129, 415, 222, 50, id >= 13 ? "重读尾声" : "重读这一段", SUN, ART, 0);
    else
        button(129, 415, 222, 50, "隐藏界面", SUN, VIEW, 0);
    focus(id > 0 && id < 15 ? ART : VIEW, 0);
}
static void records(void) {
    char n[70];
    gradient(0, 480, NAVY, INK);
    format(n, "单场最高   %d 分", save.style_best);
    header("里程簿", n);
    const char *const labels[] = {"主线投递", "邮路星数", "解锁赛车", "小镇邮戳", "累计里程",   "最高时速",
                                  "收取信件", "漂移喷射", "超越车流", "最佳连段", "无碰撞送达", "接力纪录"};
    int values[] = {save.cleared,       total_stars(), 1 + unlocked(), seals(),
                    save.meters / 1000, save.top,      save.letters,   save.drifts,
                    save.passes,        save.combo,    save.flawless,  save.record};
    const char *const suffix[] = {" / 36", " / 162", " / 7", " / 6", " km", " km/h",
                                  " 封",   " 次",    " 辆",  " 连",  " 单", " m"};
    FOR (i, 12) {
        int x = 11 + i % 2 * 232, y = 68 + i / 2 * 56;
        box(x, y, 224, 50, i % 2 ? NIGHT : INK);
        text(x + 8, y + 17, S, CLOUD, labels[i]);
        format(n, "%d%s", values[i], suffix[i]);
        right(x + 214, y + 15, width(M, n) > 127 ? S : M, i < 4 ? SUN : MINT, n);
    }
    button(14, 414, 221, 50, "公路图册", NAVY, OPEN_ALBUM, 0);
    button(241, 414, 224, 50, "返回邮局", SUN, HOME, 0);
    focus(HOME, 0);
}
static void relay(void) {
    box(0, 0, 480, 480, INK);
    horizon(160, 0, 255);
    header("接力快送", "ENDLESS");
    car_load(save.car, 0);
    oval(245, 203, 116, 21, INK);
    vehicle(239, 162, 42, 313, save.paint[save.car]);
    char n[80];
    format(n, "最佳里程    %d m", save.record);
    sticker(17, 221, n, SUN);
    paper(12, 263, 456, 116);
    text(28, 278, M, NAVY, "一口气，你能把信送多远？");
    wrap(28, 311, 420, 24, M, INK,
         "沿途穿过蓝门补时，跑完一段选一种补给。时间会带到下一站，耗尽时结算里程。");
    button(13, 404, 169, 54, "车库", NAVY, SHOP, 0);
    button(188, 400, 279, 58, "开始接力", SUN, START_RELAY, 0);
    focus(START_RELAY, 0);
}
static void rest(void) {
    char n[100];
    strip(0, 480);
    bool more = v.scene == BREAK;
    header(more ? "换一口气" : "接力结束", "ENDLESS");
    portrait(7, 18, 80, 118);
    format(n, "%d m", v.relay_score);
    text(157, 99, L, SUN, n);
    format(n, "跑过 %d 站   /   邮币 +%d", v.relay + more, v.relay_total);
    text(157, 142, M, WHITE, n);
    if (more) {
        format(n, "余时 %d 秒   /   下一站  %s", v.relay_bonus / 100, region_names[(v.relay + 1) % 6]);
        center(240, 219, M, MINT, n);
        const char *const goods[] = {"延时票    /    额外补 7 秒",
                                     "厚纸箱    /    每站多挡 1 次撞击",
                                     "冰汽水    /    每站起步能量 +32",
                                     "火花塞    /    喷射延长 0.15 秒",
                                     "宽邮袋    /    扩大蓝门收取范围",
                                     "赛车油    /    极速 +3 km/h",
                                     "小费    /    邮币 +30"};
        FOR (i, 3) {
            int pick = supply(i);
            button(30, 262 + 61 * i, 420, 47, goods[pick],
                   i == 0   ? SUN
                   : i == 1 ? NAVY
                            : PETROL,
                   PICKUP, pick);
        }
        footer("换站补 4 秒，上限 36 秒。改装持续到本轮结束。");
        focus(PICKUP, 0);
    } else {
        format(n, "最佳里程    %d m", save.record);
        center(240, 247, M, CLOUD, n);
        if (v.record) center(240, 297, L, SUN, "新的最远纪录");
        button(13, 395, 181, 58, "回到邮局", NAVY, HOME, 0);
        button(197, 395, 268, 58, "再送一趟", SUN, START_RELAY, 0);
        focus(START_RELAY, 0);
    }
}
void town_menu(void);
void secondary_menus(void) {
    switch (v.scene) {
        case GARAGE:
            garage_menu();
            break;
        case TUNING:
            tuning();
            break;
        case SETTINGS:
            setting();
            break;
        case GUIDE:
            tutorial();
            break;
        case PLAYLIST:
            radio_menu();
            break;
        case TUNES:
            tunes();
            break;
        case ALBUM:
            album();
            break;
        case GALLERY:
            gallery();
            break;
        case RECORDS:
            records();
            break;
        case RELAY:
            relay();
            break;
        case RUN_END:
        case BREAK:
            rest();
            break;
        case PRACTICE:
            town_menu();
            break;
        default:
            box(0, 0, 480, 480, INK);
            break;
    }
}
