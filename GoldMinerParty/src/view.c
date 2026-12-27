/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <math.h>
#include <stdio.h>
#include "art.h"

static const box_t home_buttons[] = {
    {9, 95, 135, 32}, {9, 131, 135, 32}, {9, 167, 135, 32},
    {6, 207, 77, 27}, {86, 207, 57, 27}, {146, 207, 57, 27}, {206, 207, 108, 27}
};
static const box_t back = {255, 6, 59, 26};
static const box_t direct_tab = {24, 68, 133, 29}, server_tab = {163, 68, 133, 29};
static const box_t create = {24, 133, 133, 39}, join = {163, 133, 133, 39};
static const box_t address = {24, 100, 272, 29};
static const box_t erase = {219, 108, 76, 28}, clear = {219, 77, 76, 28};
static const box_t colon = {219, 139, 76, 28}, confirm = {219, 170, 76, 28};
static const box_t cancel = {99, 150, 122, 29};
static const box_t prev = {17, 204, 86, 29}, next = {217, 204, 86, 29};
static const box_t rules[] = {
    {6, 124, 88, 30}, {97, 124, 56, 30}, {156, 124, 65, 30}, {224, 124, 90, 30}
};
static const box_t pairs = {8, 195, 83, 35}, launch = {98, 195, 124, 35};
static const box_t menu = {137, 0, 46, 40};
static const box_t music = {46, 106, 110, 30}, fx = {164, 106, 110, 30};
static const box_t leave = {46, 148, 110, 33}, resume = {164, 148, 110, 33};
static const box_t lobby = {21, 193, 130, 35}, again = {169, 193, 130, 35};
static void brackets(int x, int y, int w, int h, int pulse);

int view_frame_mix(const screen_t *s)
{
    unsigned step = s->local ? TICK_MS : TICK_MS * 2;
    if (s->current.tick == s->previous.tick || s->local) return 100;
    unsigned age = s->now - s->received_at;
    return age < step ? (int)(age * 100 / step) : 100;
}

static int seconds(const snapshot_t *r)
{
    return (r->timer + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
}

static void home_page(const screen_t *s)
{
    plain("bg_start_menu.png", 0, 0);
    gm_blit("text_goldminer.png", 0, 7, 21, -.055f, .65f, .72f, 0, 0);
    ribbon(76, 56, 103, "矿工派对");
    spark(18, 13, s->now / 120 % 6, PAPER);
    spark(130, 51, (s->now / 120 + 3) % 6, PAPER);
    spark(149, 21, 2, CREAM);
    button(home_buttons[0], "  电脑对战", GOLD);
    button(home_buttons[1], "  同屏双人", EMERALD);
    button(home_buttons[2], "  局域网联机", WOOD);
    icon("gold_big.png", 34, 109, 20);
    plain("diamond.png", 25, 139);
    plain("diamond.png", 32, 145);
    blit("hook_sheet.png", 0, 33, 175, .3f, 6, 0);
    button(home_buttons[3], "经典单人", COAL);
    button(home_buttons[4], "玩法", COAL);
    button(home_buttons[5], "战绩", COAL);
    button(home_buttons[6], s->profile.music ? "音乐  开" : "音乐  关", COAL);
    border_rails(s, "黄金矿工", "一人练手  /  同屏双人  /  四人联机");
}

static void net_page(const screen_t *s)
{
    plain("bg_goal.png", 0, 0);
    gm_blit("text_goldminer.png", 0, 160, 5, 0, .77f, .77f, 106, 0);
    plaque((box_t){15, 50, 290, 168}, COAL);
    ribbon(160, 41, 128, "局域网派对");
    button(back, "返回", COAL);
    button(direct_tab, "设备直连", s->direct ? EMERALD : COAL);
    button(server_tab, "电脑服务", s->direct ? COAL : EMERALD);
    if (s->direct) {
        middle(160, 108, "连接同一 Wi-Fi，确保在同一网段", CREAM);
        middle(160, 179, "其他玩家输入房主的八位房间号", PAPER);
        middle(160, 196, "房主离开后房间关闭", HONEY);
    } else {
        const char *ip = s->profile.address;
        int loopback = !strncmp(ip, "127.", 4);
        plaque(address, WOOD);
        label(37, 108, loopback ? "模拟器" : "电脑地址", HONEY);
        label(94, 108, *ip ? ip : "点此填写", PAPER);
        middle(266, 108, "修改", CREAM);
        middle(160, 179, "先在电脑上启动房间服务，用四位房间号", CREAM);
        middle(160, 196, loopback ? "真机请改填电脑的局域网地址" : "所有玩家填写同一台电脑的地址", HONEY);
    }
    button(create, "创建房间", GOLD);
    button(join, "加入房间", EMERALD);
    border_rails(s, "矿区电报站", s->direct ? "设备直连，无需电脑" : "默认端口 17881   /   支持 2-4 人");
}

static box_t key_cell(int col, int row) { return (box_t){30 + col * 62, 77 + row * 31, 55, 28}; }

static int key_at(int page, int row, int col)
{
    static const int keypad[4][3] = {
        {KEY_1, KEY_2, KEY_3}, {KEY_4, KEY_5, KEY_6},
        {KEY_7, KEY_8, KEY_9}, {NONE, KEY_0, KEY_DOT}
    };
    int key = keypad[row][col];
    return page == CODE_SCREEN && key == KEY_DOT ? NONE : key;
}

/* Leave one extra gap between the three- and five-digit groups. Preserve leading zeroes. */
static void room_number(int x, int y, const char *code, int direct, int spaced)
{
    char digits[17];
    int n = 0;
    for (int i = 0; i < (direct ? 8 : 4); ++i) {
        if (spaced && i) digits[n++] = ' ';
        if (direct && i == 3) digits[n++] = ' ';
        digits[n++] = *code ? *code++ : '_';
    }
    digits[n] = 0;
    headline(x, y, digits, HONEY);
}

static void edit_page(const screen_t *s)
{
    int editing = s->page == ADDRESS_SCREEN;
    backdrop();
    ribbon(146, 10, 151, editing ? "房间服务地址" : s->direct ? "输入八位房间号" : "输入房间号");
    button(back, "返回", COAL);
    slab((box_t){28, 40, 270, 33}, BRASS);
    slab((box_t){29, 41, 268, 31}, DARK);
    if (editing) middle(160, 50, *s->entry ? s->entry : "192.168.1.10:17881", *s->entry ? PAPER : DIM);
    else room_number(160, 44, s->entry, s->direct, 1);
    for (int row = 0; row < 4; ++row) for (int col = 0; col < 3; ++col) {
        int key = key_at(s->page, row, col);
        if (!key) continue;
        char digit[] = {key == KEY_DOT ? '.' : (char)('0' + key - KEY_0), 0};
        button(key_cell(col, row), digit, WOOD);
    }
    button(clear, "清空", SCARLET);
    button(erase, "退格", COAL);
    if (editing) button(colon, ":", WOOD);
    button(confirm, editing ? "保存" : "加入", GOLD);
    shadow(160, 212, editing ? "格式   IPv4   或   IPv4:端口" : "房间号显示在房主的准备大厅", CREAM);
    border_rails(s, "矿区电报站", !editing && s->direct ? "请与房主连接同一 Wi-Fi" : "请连接同一个房间服务");
}

static void about_page(const screen_t *s)
{
    static const char *const titles[GUIDE_PAGES] = {"下钩诀窍", "派对赛制", "装备铺", "半路截矿"};
    static const char *const lines[][4] = {
        {"看准方向点矿区放钩", "没抓到时再点可提前收钩",
         "货物过黄区再点，提速并多赚25%", "点炸药炸掉负重，附近矿物折半计钱"},
        {"夺金赛  累计收入最高者夺冠", "合力运金  合作达标，过半轮获胜",
         "双队对抗  同色两人合计总收入", "悬赏争夺  勾回带皇冠的矿多赚500"},
        {"大力水  回收速度提高55%", "石头书  石头六倍钱，也算连击",
         "宝石蜡  钻石多400，福袋保底500", "爆破包  每轮配备三支炸药"},
        {"红色角标代表对手的货物可抢", "钩爪变红就放钩，碰货才算截获",
         "勾住就回拉，瞄准货物前方", "同队不能抢，靠近井口也安全"}
    };
    static const char *const tips[] = {
        "六秒内连抓有奖，最后八秒加速", "同屏各点自己半边，炸药在外侧",
        "点自己的座位切装备，局间可重选", "截获后短暂保护，货到井口才计分"
    };
    int stats = s->page == STATS_SCREEN;
    int page = s->guide;
    backdrop();
    button(back, "返回", COAL);
    ribbon(153, 10, 146, stats ? "我的矿工簿" : titles[page]);
    plaque((box_t){10, 42, 300, 145}, COAL);
    if (!stats) {
        for (int i = 0; i < 4; ++i) {
            int y = 55 + i * 31;
            if (page == 2) icon(gear_sprite[i + 1], 37, y + 5, 24);
            else if (page == 1 && i == 3) crown(36, y);
            else if (page == 3 && i == 1) gm_raid_claw(36, y - 1, -.3f);
            else if (!page && !i)
                blit("hook_sheet.png", 0, 36, y - 1, -.3f, 6, 0);
            else if (page == 3 && i == 3) icon("question_bag.png", 36, y + 6, 20);
            else {
                static const char *const icons[] = {"gold_big.png", "mole_sheet.png", "diamond.png", "dynamite.png"};
                if (i == 1) blit("mole_sheet.png", s->now / 140 % 6, 36, y + 6, 0, 9, 7);
                else icon(icons[i], 36, y + 6, 20);
            }
            if (page == 3 && i == 0) brackets(36, y + 6, 17, 16, 0);
            label(56, y, lines[page][i], i & 1 ? CREAM : PAPER);
            if (i != 3) gm_rect(55, y + 21, 230, 1, OAK, 255);
        }
        button(prev, "上一页", WOOD);
        button(next, page == GUIDE_PAGES - 1 ? "第一页" : "下一页", GOLD);
        for (int i = 0; i < GUIDE_PAGES; ++i)
            slab((box_t){126 + i * 20, 214, 8, 8}, page == i ? HONEY : DARK);
        if (gm_pad() < 20) shadow(160, 188, tips[page], HONEY);
        border_rails(s, "入矿手册", tips[page]);
    } else {
        const profile_t *p = &s->profile;
        static const char *const names[] = {"完赛场次", "胜利场次", "累计收获", "最高连击", "单场纪录"};
        unsigned points[] = {p->matches, p->wins, p->catches, p->combo, p->record};
        for (int i = 0; i < 5; ++i) {
            char n[32];
            snprintf(n, sizeof n, i == 4 ? "$%u" : "%u", points[i]);
            label(94, 56 + 24 * i, names[i], CREAM);
            label(270 - width_of(n), 56 + 24 * i, n, HONEY);
        }
        gm_blit("miner_sheet.png", 4 + s->now / 260 % 3, 54, 144, 0, 1.65f, 1.65f, 16, 40);
        button((box_t){72, 198, 176, 30}, p->sounds ? "派对音效  开" : "派对音效  关", WOOD);
        border_rails(s, "本机战绩", "同屏记录一号矿工，经典高分另存");
    }
}

static box_t slot_box(int i) { return (box_t){6 + 78 * i, 40, 74, 79}; }

static uint16_t color_for(const snapshot_t *r, int i)
{
    if (r->mode == TEAMS) return team(r, i) ? PINK : TEAL;
    return player_colors[i];
}

static const char *who(const screen_t *s, int i)
{
    const snapshot_t *r = &s->current;
    const seat_t *p = r->seats + i;
    if (p->status == ROBOT) return "电脑";
    if (p->status == RELIEF) return "代班";
    if (p->status == FINISHED) return "离线";
    if (s->local == 2 && i < 2) return i ? "右侧" : "左侧";
    if (i == r->you) return "我";
    if (r->phase == FINAL) return i == r->host ? "房主" : "玩家";
    return i == r->host ? "房主" : p->ready ? "就绪" : "等待";
}

static int direct_host(const screen_t *s)
{
    return !s->local && s->direct && s->current.you == s->current.host;
}

static void lobby_page(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    int host = r->you == r->host;
    char text[48];
    backdrop();
    if (s->local) ribbon(149, 9, 166, s->local == 2 ? "同屏双人" : "电脑对战");
    else {
        shadow(s->direct ? 33 : 49, 14, "房间号", CREAM);
        room_number(119, 8, s->direct ? s->direct_code : r->code, s->direct, 0);
        shadow(s->direct ? 212 : 201, 14, host ? "我是房主" : "等候开局", host ? TEAL : PAPER);
    }
    button(back, direct_host(s) ? "解散" : "离开", COAL);
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = &r->seats[i];
        box_t a = slot_box(i);
        int x = a.x + a.w / 2, y = a.y;
        uint16_t c = color_for(r, i);
        plaque(a, COAL);
        if (p->status == OPEN_SEAT) {
            gm_rect(x - 7, y + 32, 15, 3, BRASS, 255);
            gm_rect(x - 1, y + 26, 3, 15, BRASS, 255);
            middle(x, y + 57, host ? "加电脑" : "空位", DIM);
            continue;
        }
        slab((box_t){a.x + 4, y + 5, a.w - 8, 15}, c);
        snprintf(text, sizeof text, "P%d %s", i + 1, who(s, i));
        middle(x, y + 7, text, DARK);
        int small = i == r->you || (s->local == 2 && i == 1);
        int frame = (s->now / 330 + i) % 9 < 2 ? 1 : 0;
        gm_blit("miner_sheet.png", 4 + frame, x, y + 57, 0, .94f, .94f, 16, 40);
        if (p->status == HUMAN && p->ready) {
            if (host && i == r->host && !s->local) crown(x - 21, y + 24);
            else {
                gm_line(x - 25, y + 30, x - 22, y + 33, TEAL, 255);
                gm_line(x - 22, y + 33, x - 17, y + 25, TEAL, 255);
            }
        }
        if (p->status == ROBOT) middle(x, y + 59, host ? "移除" : "就绪", DIM);
        else middle(x, y + 59, gear_name[p->choice], small ? HONEY : CREAM);
    }
    int style = host ? WOOD : COAL;
    button(rules[0], mode_name[r->mode], host ? EMERALD : style);
    snprintf(text, sizeof text, "%u轮", r->rounds);
    button(rules[1], text, style);
    snprintf(text, sizeof text, "%u秒", r->duration);
    button(rules[2], text, style);
    static const char *const diff[] = {"电脑 休闲", "电脑 普通", "电脑 高手"};
    button(rules[3], diff[r->difficulty], style);
    static const char *const desc[] = {
        "累计收入最高的矿工夺冠", "大家合力达标，过半轮获胜",
        "同色矿工一队，两人收入相加", "抢带皇冠的矿，每次多赚500"
    };
    shadow(160, 161, desc[r->mode], CREAM);
    int error = can_start(r);
    const char *tip = host && error ? errors[error] : "点自己换装备，点空位加电脑";
    if (!host) tip = "点自己换装备，准备后等房主开始";
    shadow(160, 177, tip, HONEY);
    if (r->mode == TEAMS && host) button(pairs, "换队友", WOOD);
    button(launch, host ? "开始比赛" : r->seats[r->you].ready ? "取消准备" : "我准备好啦",
           host && error ? LOCKED : GOLD);
    snprintf(text, sizeof text, "%d / 4", participants(r));
    shadow(269, 206, text, CREAM);
    border_rails(s, "准备大厅", gear_note[r->seats[r->you].choice]);
}

static box_t bomb_box(const screen_t *s, int id)
{
    int wide = gm_pad() >= 32;
    int right = s->local == 2 && id == 1;
    return (box_t){right ? 270 : 4, wide ? 245 : 207, 46, wide ? 30 : 29};
}

int view_bomb(const screen_t *s, int id, int x, int y)
{
    return inside(bomb_box(s, id), x, y);
}

static void bomb_button(const screen_t *s, int id)
{
    const seat_t *p = &s->current.seats[id];
    box_t a = bomb_box(s, id);
    plaque(a, !p->bombs ? LOCKED : p->carried ? SCARLET : COAL);
    icon("dynamite.png", a.x + 12, a.y + 14, 19);
    char text[8];
    snprintf(text, sizeof text, "x%u", p->bombs);
    label(a.x + 23, a.y + 8, text, p->bombs ? HONEY : DIM);
}

static const char *instruction(const seat_t *p)
{
    if (p->hook == AIM) return "点按放钩";
    if (p->hook == OUT) return "再点收钩";
    if (!p->carried) return "正在收钩";
    if (p->power == POWER_HIT) return "加速 +25%";
    if (p->power == POWER_MISS) return "错过时机";
    if (sweet_spot(p)) return "现在点按";
    return p->reel < 32 ? "等进黄区" : "正在收钩";
}

static void pad_button(const screen_t *s, int id, int lock)
{
    int two = s->local == 2;
    const seat_t *p = &s->current.seats[id];
    int x = id && two ? 163 : 54;
    int w = two ? 103 : 261;
    char t[64];
    const char *action = lock ? "点按截矿" : instruction(p);
    int style = lock ? SCARLET : sweet_spot(p) ? GOLD : p->power == POWER_HIT ? EMERALD : WOOD;
    if (two) snprintf(t, sizeof t, "P%d %s", id + 1, action);
    else snprintf(t, sizeof t, "P%d  %s  /  %s", id + 1, gear_name[p->gear], action);
    button((box_t){x, 245, w, 30}, t, style);
}

static void draw_controls(const screen_t *s, unsigned locks)
{
    const snapshot_t *r = &s->current;
    int pad = gm_pad() >= 32;
    if (pad) {
        char heading[48];
        snprintf(heading, sizeof heading, "%s  %d / %d", mode_name[r->mode], r->round, r->rounds);
        border_rails(s, heading, 0);
        /* Keep interception messages off the moving ore and the power meter.
         * Each miner has a fixed notification position above their winch. */
        for (int i = 0; i < SEATS; ++i) {
            const seat_t *p = r->seats + i;
            if (!active(p) || !p->raid || p->raid_age >= 25) continue;
            int x = p->anchor < 60 ? 23 : p->anchor == 113 ? 68 :
                    p->anchor == 194 ? 252 : p->anchor > 250 ? 297 :
                    p->anchor < 160 ? 45 : 275;
            int y = -gm_pad() / 2, won = p->raid == RAID_WON;
            slab((box_t){x - 21, y - 11, 42, 24}, INK);
            slab((box_t){x - 20, y - 10, 40, 22}, won ? MINT : RED);
            shadow(x, y - 5, won ? "截获!" : "被抢!", PAPER);
        }
    }
    for (int j = 0; j < (s->local == 2 ? 2 : 1); ++j) {
        int id = j ? 1 : r->you;
        bomb_button(s, id);
        int lock = locks & (1u << id);
        if (pad) pad_button(s, id, lock);
        else if (lock) {
            /* The short guide can disappear behind the timer at a shallow
             * angle. Keep the compact cue directly beneath this seat's card. */
            int anchor = r->seats[id].anchor;
            int x = anchor < 160 ? anchor - 28 : anchor + 40;
            slab((box_t){x - 16, 41, 32, 17}, INK);
            slab((box_t){x - 15, 42, 30, 15}, RED);
            middle(x, 44, "截矿", PAPER);
        }
    }
    if (s->local == 2) {
        for (int y = 65; y < 239; y += 10) gm_rect(159, y, 1, 3, CREAM, 145);
        if (!pad && r->phase == PLAY && r->tick < 5 * TICKS_PER_SECOND) {
            for (int i = 0; i < 2; ++i) {
                const seat_t *p = &r->seats[i];
                if (p->hook != AIM || (locks & (1u << i))) continue;
                int x = i ? 270 : 50;
                gm_rect(x - 39, 42, 78, 16, INK, 190);
                middle(x, 44, i ? "P2 点右边" : "P1 点左边", color_for(r, i));
            }
        }
    }
}

static void draw_ores(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    for (int j = 0; j < r->ore_count; ++j) {
        const ore_t *o = &r->ores[j], *old = &s->previous.ores[j];
        int k = o->kind;
        if (!k) continue;
        int x = o->x, y = o->y, w = ore_width[k], h = ore_height[k];
        if (k == O_MOLE || k == O_GEM_MOLE) {
            int dir = 1;
            if (old->kind == k && abs((int)o->x - old->x) < 8) {
                int mix = view_frame_mix(s);
                x = (o->x * mix + old->x * (100 - mix)) / 100;
                dir = o->x < old->x ? -1 : 1;
            }
            gm_blit(ore_sprite[k], 1 + r->tick / 3 % 6, x + 9, y, 0, dir, 1, 9, 0);
        } else plain(ore_sprite[k], x, y);
        int frame = (r->tick + 13 * j) % 85;
        if (k == O_BIG && frame < 18)
            blit("gold_big_fx_sheet.png", frame / 2, x + w / 2, y + h / 2, 0, 27, 27);
        if (k == O_GEM || k == O_GEM_MOLE)
            spark(x + w - 1, y, (r->tick / 3 + j) % 5, PAPER);
        if (k == O_TNT) spark(x + w / 2 + 3, y + 1, r->tick / 3 % 3 + 1, CORAL);
        if (j == r->target) {
            crown(x + w / 2, y - 12 - (r->tick / 6 % 2));
            for (int d = 0; d <= 1; ++d) {
                int edge = d ? x + w + 2 : x - 3;
                gm_rect(edge, y, 1, h, HONEY, 255);
                gm_rect(edge + (d ? -3 : 0), y, 4, 1, PAPER, 255);
                gm_rect(edge + (d ? -3 : 0), y + h - 1, 4, 1, PAPER, 255);
            }
        }
    }
}

static void brackets(int x, int y, int w, int h, int pulse)
{
    for (int sy = -1; sy <= 1; sy += 2) {
        for (int sx = -1; sx <= 1; sx += 2) {
            int a = x + sx * (w / 2 + 3 + pulse), b = y + sy * (h / 2 + 3 + pulse);
            int x0 = a - (sx > 0 ? 5 : 0), y0 = b - (sy > 0 ? 5 : 0);
            gm_rect(x0 - 1, b - 1, 8, 4, INK, 255);
            gm_rect(a - 1, y0 - 1, 4, 8, INK, 255);
            gm_rect(x0, b, 6, 2, CORAL, 255);
            gm_rect(a, y0, 2, 6, CORAL, 255);
            gm_rect(a, b, 2, 2, CREAM, 255);
        }
    }
}

/* Predict once per controlled miner. The claw and its control must reflect
 * the exact same displayed sweep tick, including on a shared touch screen. */
static unsigned draw_hooks(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    int mix = view_frame_mix(s);
    unsigned locks = 0;
    for (int z = 1; z <= SEATS; ++z) {
        int i = (r->you + z) % SEATS;
        const seat_t *p = &r->seats[i], *old = &s->previous.seats[i];
        if (!active(p)) continue;
        int x = p->x, y = p->y;
        if (old->status == p->status && old->anchor == p->anchor &&
            !(old->hook == BACK && p->hook == AIM)) {
            x = (old->x * (100 - mix) + x * mix) / 100;
            y = (old->y * (100 - mix) + y * mix) / 100;
        }
        float dx = x - (int)p->anchor, dy = y - ANCHOR_Y;
        if (p->hook == AIM) {
            aim_direction(s->aim_frame[i], r->round, p->anchor, r->mode, &dx, &dy);
            dx *= 15;
            dy *= 15;
        }
        float angle = -atan2f(dx, dy);
        float length = sqrtf(dx * dx + dy * dy);
        float base = length > 13 ? 1 - 13 / length : 0;
        float hx = p->anchor + dx * base, hy = ANCHOR_Y + dy * base;
        int mine = i == r->you || (s->local == 2 && i == 1);
        uint16_t c = color_for(r, i);
        int lock = 0;
        if (mine && p->hook == AIM && r->phase == PLAY) {
            lock = r->mode != COOP && raid_target(&s->current, i, s->aim_frame[i]) >= 0;
            if (lock) locks |= 1u << i;
            for (int j = 0; j < 4; ++j) {
                float f = 1.6f + j * .52f;
                int a = p->anchor + dx * f, b = ANCHOR_Y + dy * f;
                if (b < 42 || (b < 59 && a > 110 && a < 210)) continue;
                if (lock) {
                    gm_rect(a - 1, b - 1, 4, 4, INK, 216);
                    gm_rect(a, b, 2, 2, RGB(255, 24, 24), 255);
                } else {
                    gm_rect(a, b, 2, 2, INK, 210);
                    gm_rect(a, b, 1, 1, c, 255);
                }
            }
        }
        gm_line(p->anchor, ANCHOR_Y, hx, hy, INK, 255);
        if (p->hook != AIM) gm_line(p->anchor - 1, ANCHOR_Y, hx - 1, hy, c, mine ? 255 : 155);
        if (p->carried) {
            int k = p->carried;
            blit(ore_sprite[k], 0, x, y, angle, ore_width[k] * .5f, ore_height[k] * .33f);
            if (p->exposed && (rivals(r, r->you, i) || (s->local == 2 && rivals(r, 1, i)))) {
                float shift = length > 0 ? ore_height[k] / (6.f * length) : 0;
                brackets(x + dx * shift, y + dy * shift, ore_width[k], ore_height[k],
                         (r->tick / 5) & 1);
            }
            if (p->lode) crown(x, y + 8);
            if (p->power == POWER_HIT) {
                spark(x + 10, y + 5, 1 + r->tick % 4, HONEY);
                spark(x - 7, y + 12, 3 - r->tick % 3, PAPER);
            }
        }
        /* Frame 1 is intentionally a single jaw in the inherited sheet.
         * Empty hooks need the open pair throughout the complete flight. */
        float spread = p->hook == OUT ? 1.24f : 1.f;
        if (lock) gm_raid_claw(hx, hy, angle);
        else gm_blit("hook_sheet.png", p->carried ? 2 : 0, hx, hy, angle, spread, 1, 6.5f, 0);
        if (p->hook == OUT && length > 1) {
            int joint_x = (int)(hx + dx * 8 / length + .5f);
            int joint_y = (int)(hy + dy * 8 / length + .5f);
            gm_rect(joint_x - 1, joint_y - 1, 3, 3, INK, 255);
            gm_rect(joint_x, joint_y, 1, 1, c, 255);
        }
        if (p->burst_age < 18) {
            int frame = p->burst_age * 2 / 3;
            blit("bigger_explosive_fx_sheet.png", frame, p->burst_x, p->burst_y, 0, 50, 50);
        }
        if (p->raid == RAID_WON && p->raid_age < 14 && p->carried) {
            spark(x - 12, y, 4 - p->raid_age % 4, HONEY);
            spark(x + 12, y + 6, 2 + p->raid_age % 3, CREAM);
        }
        if (p->points && p->age < 23) {
            char text[20];
            snprintf(text, sizeof text, "+$%u", p->points);
            int py = 85 - p->age;
            slab((box_t){p->anchor - width_of(text) / 2 - 3, py - 2, width_of(text) + 6, 16}, DARK);
            middle(p->anchor, py, text, c);
            if (p->combo > 1) {
                snprintf(text, sizeof text, "%d连击", p->combo);
                shadow(p->anchor, py + 15, text, HONEY);
            }
        }
        if (mine && p->carried) {
            /* Reserve the centre for a five-digit cooperative score and quota. */
            int cx = p->anchor == 113 ? 84 : p->anchor == 194 ? 232 : (int)p->anchor;
            int left = cx - 23;
            slab((box_t){left, 45, 46, 8}, INK);
            gm_rect(left + 2, 47, 42, 4, GRAIN, 255);
            gm_rect(left + 15, 47, 17, 4, HONEY, 255);
            gm_rect(left + 1 + p->reel * 41 / 100, 45, 3, 8, PAPER, 255);
            if (p->power || sweet_spot(p)) {
                slab((box_t){left - 5, 54, 56, 15}, p->power == POWER_MISS ? RED : MINT);
                middle(cx, 56, p->power == POWER_HIT ? "快收!" :
                       p->power == POWER_MISS ? "错过" : "点按!", PAPER);
            }
        }
    }
    return locks;
}

static void miners(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = &r->seats[i];
        if (!active(p)) continue;
        uint16_t c = color_for(r, i);
        int frame = p->hook == BACK ? r->tick / 4 % 3 : p->hook == OUT ? 2 : 0;
        blit("miner_sheet.png", frame, p->anchor + 7, PLATFORM_Y - 1, 0, 16, 40);
        int mine = i == r->you || (s->local == 2 && i == 1);
        int x = p->anchor < 160 ? p->anchor - 45 : p->anchor + 23;
        char t[18];
        slab((box_t){x, 2, 35, 34}, mine ? INK : OAK);
        slab((box_t){x + 1, 3, 33, 14}, c);
        snprintf(t, sizeof t, "P%d%s", i + 1, mine ? "*" : p->status != HUMAN ? "C" : "");
        middle(x + 17, 4, t, INK);
        if (p->score > 99999) snprintf(t, sizeof t, "%uk", p->score / 1000);
        else snprintf(t, sizeof t, "%u", p->score);
        if (gm_pad() < 32 && p->raid && p->raid_age < 22) {
            int won = p->raid == RAID_WON;
            slab((box_t){x + 1, 18, 33, 17}, won ? MINT : RED);
            middle(x + 17, 20, won ? "截获" : "被抢", PAPER);
        } else middle(x + 17, 20, t, HONEY);
        gm_rect(p->anchor - 7, PLATFORM_Y - 2, 23, 2, c, 255);
    }
    int sec = seconds(r);
    char t[24];
    slab((box_t){138, 1, 44, 37}, sec <= 8 && r->phase == PLAY ? RED : DARK);
    snprintf(t, sizeof t, "%ds", sec);
    middle(160, 4, t, HONEY);
    if (gm_pad() < 32) {
        snprintf(t, sizeof t, "%d/%d", r->round, r->rounds);
        label(141, 20, t, CREAM);
    }
    int x = gm_pad() < 32 ? 165 : 153;
    for (int i = 0; i < 3; ++i) gm_rect(x, 21 + 4 * i, 12, 2, CREAM, 255);
}

static void score_strip(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    char t[52];
    t[0] = 0;
    if (r->phase == HAUL) {
        snprintf(t, sizeof t, "收最后一钩");
    } else if (r->mode == COOP)
        snprintf(t, sizeof t, "$%u/%u", earnings(r, -1, 1), r->goal);
    else if (r->mode == TEAMS)
        snprintf(t, sizeof t, "%u-%u", earnings(r, 0, 0), earnings(r, 1, 0));
    else if (r->mode == BOUNTY && r->target != NO_TARGET)
        snprintf(t, sizeof t, "+500 %us", (r->target_time + 24) / 25);
    else if (r->timer <= RUSH_TICKS && r->phase == PLAY)
        snprintf(t, sizeof t, "冲刺!");
    if (*t) {
        int w = width_of(t) + 10;
        slab((box_t){160 - w / 2, 41, w, 16}, DARK);
        if (r->mode == TEAMS && r->phase != HAUL) {
            int left = 160 - width_of(t) / 2;
            char *cut = strchr(t, '-');
            if (cut) {
                *cut = 0;
                label(left, 43, t, TEAL);
                label(left + width_of(t), 43, "-", PAPER);
                label(left + width_of(t) + 6, 43, cut + 1, PINK);
            }
        } else middle(160, 43, t, r->mode == COOP && earnings(r, -1, 1) >= r->goal ? TEAL : HONEY);
    }
    if (r->phase == COUNTDOWN) {
        char title[44];
        snprintf(title, sizeof title, "第%d轮  %s", r->round, mode_name[r->mode]);
        plaque((box_t){77, 79, 166, 78}, COAL);
        ribbon(160, 70, 143, title);
        snprintf(t, sizeof t, "%d", seconds(r));
        headline(160, 99, t, HONEY);
        const char *note = s->local == 2 ? "左边P1  右边P2" :
                           r->mode == BOUNTY ? "皇冠每七秒转移" :
                           r->mode == TEAMS ? "同色矿工一队" : "点矿区放钩";
        if (r->mode == COOP) {
            snprintf(t, sizeof t, "全队目标 $%u", r->goal);
            note = t;
        }
        middle(160, 133, note, PAPER);
    } else if (r->phase == PLAY && r->tick < 14)
        headline(160, 96, "开挖!", HONEY);
}

static void play_page(const screen_t *s)
{
    char bg[] = "bg_level_A.png";
    bg[9] = 'A' + s->current.bg;
    plain(bg, 0, PLATFORM_Y);
    plain("bg_top.png", 0, 0);
    draw_ores(s);
    miners(s);
    if (s->current.phase == PLAY) score_strip(s);
    unsigned locks = draw_hooks(s);
    draw_controls(s, locks);
    if (s->current.phase != PLAY) score_strip(s);
}

static box_t kit_box(int j, int player)
{
    return (box_t){6 + 78 * j, 154 + player * 33, 74, 29};
}

static void gear_page(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    int two = s->local == 2;
    char text[64];
    backdrop();
    snprintf(text, sizeof text, "第%d轮结算  /  装备铺", r->round);
    ribbon(116, 6, 192, text);
    button(back, "菜单", COAL);
    plaque((box_t){7, 35, 212, 65}, COAL);
    int line = 0;
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = &r->seats[i];
        if (!active(p)) continue;
        snprintf(text, sizeof text, "P%d  +%u", i + 1, p->round_score);
        int x = 22 + line % 2 * 96, y = 44 + line / 2 * 15;
        label(x, y, text, color_for(r, i));
        ++line;
    }
    if (r->mode == COOP)
        snprintf(text, sizeof text, "%s  合力达标 %d/%d",
            earnings(r, -1, 1) >= r->goal ? "成功" : "未达标", r->stars, r->round);
    else if (r->mode == TEAMS)
        snprintf(text, sizeof text, "青队%u  红队%u", earnings(r, 0, 0), earnings(r, 1, 0));
    else snprintf(text, sizeof text, "免费选一件下轮装备");
    middle(112, 75, text, HONEY);
    blit("shopkeeper_sheet.png", 0, 227, 38, 0, 0, 0);
    gm_rect(6, 99, 308, 49, OAK, 255);
    plain("shop_table.png", 6, 142);
    gm_rect(6, 155, 308, 53, OAK, 255);
    for (int j = 0; j < 4; ++j) {
        int item = j + 1, x = 43 + 78 * j;
        icon(gear_sprite[item], x, 121, 38);
        for (int k = 0; k <= two; ++k) {
            int id = k ? 1 : r->you;
            int picked = r->seats[id].choice == item;
            if (two) snprintf(text, sizeof text, "P%d %s", k + 1, gear_name[item]);
            else snprintf(text, sizeof text, "%s", gear_name[item]);
            button(kit_box(j, k), text, picked ? k ? EMERALD : GOLD : COAL);
        }
    }
    unsigned chosen = r->seats[r->you].choice;
    if (!two) {
        shadow(160, 190, gear_note[chosen], CREAM);
        snprintf(text, sizeof text, "下轮倒计时  %d秒", seconds(r));
    } else snprintf(text, sizeof text, "各选一行  /  剩余%d秒", seconds(r));
    shadow(160, 220, text, HONEY);
    gm_rect(5, 236, 310 * r->timer / SHOP_TICKS, 3, HONEY, 255);
    border_rails(s, "矿工补给站", two ? "上行一号矿工  /  下行二号矿工" : "装备每轮重选，无需花费战绩");
}

static void standings(const screen_t *s)
{
    const snapshot_t *r = &s->current;
    char text[64];
    int order[SEATS], count = 0;
    for (int i = 0; i < SEATS; ++i) {
        if (!r->seats[i].status) continue;
        int pos = count++;
        while (pos && r->seats[order[pos - 1]].score < r->seats[i].score) {
            order[pos] = order[pos - 1];
            --pos;
        }
        order[pos] = i;
    }
    plain("bg_goal.png", 0, 0);
    for (int j = 0; j < 24; ++j) {
        int x = (j * 103 + s->now / 38) % 320;
        int y = (s->now / 13 + j * 47) % 240;
        gm_rect(x, y, 3, 6, player_colors[j % 4], 255);
    }
    plaque((box_t){13, 30, 294, 152}, COAL);
    int result = win_state(r, r->you);
    if (r->mode == COOP)
        snprintf(text, sizeof text, "达标 %d/%d  %s", r->stars, r->rounds, result > 0 ? "全员胜利" : "再接再厉");
    else if (r->mode == TEAMS) {
        unsigned a = earnings(r, 0, 0), b = earnings(r, 1, 0);
        snprintf(text, sizeof text, "青队%u  红队%u", a, b);
    } else if (count > 1 && r->seats[order[0]].score == r->seats[order[1]].score)
        snprintf(text, sizeof text, "平分秋色  /  并列第一");
    else snprintf(text, sizeof text, "淘金冠军  P%d", order[0] + 1);
    ribbon(141, 13, 188, text);
    button(back, direct_host(s) ? "解散" : "离开", COAL);
    label(42, 48, "矿工", BRASS);
    middle(117, 48, r->mode == COOP ? "头名" : "截矿", BRASS);
    middle(158, 48, "收获", BRASS);
    middle(198, 48, "连击", BRASS);
    label(238, 48, "总收入", BRASS);
    gm_rect(30, 64, 260, 1, OAK, 255);
    for (int j = 0; j < count; ++j) {
        int id = order[j], y = 67 + ((2 * j + 1) * 90 / (2 * count)) - 6;
        const seat_t *p = &r->seats[id];
        if ((r->mode == TEAMS && win_state(r, id) > 0) ||
            (r->mode != TEAMS && p->score && p->score == r->seats[order[0]].score))
            crown(33, y + 1);
        snprintf(text, sizeof text, "P%d  %s", id + 1, who(s, id));
        label(47, y, text, color_for(r, id));
        snprintf(text, sizeof text, "%u", r->mode == COOP ? p->wins : p->steals);
        middle(117, y, text, CREAM);
        snprintf(text, sizeof text, "%u", p->catches);
        middle(158, y, text, CREAM);
        snprintf(text, sizeof text, "x%u", p->best_combo);
        middle(198, y, text, CREAM);
        snprintf(text, sizeof text, "$%u", p->score);
        label(278 - width_of(text), y, text, HONEY);
    }
    const char *foot = result > 0 ? "满载而归!" : !result ? "这次打成平手" : "下一钩再见分晓";
    if (r->mode == TEAMS) foot = result > 0 ? "我方胜利!" : result < 0 ? "对方胜利" : "两队平手";
    if (s->local == 2 && r->mode == TEAMS) {
        unsigned blue = earnings(r, 0, 0), red = earnings(r, 1, 0);
        foot = blue == red ? "两队平手" : blue > red ? "青队胜利!" : "红队胜利!";
    } else if (s->local == 2 && r->mode != COOP) foot = "再来一局，轮到谁夺冠?";
    middle(160, 161, foot, PAPER);
    if (r->you == r->host) {
        button(lobby, "回准备厅", WOOD);
        button(again, "再来一局", can_start(r) ? LOCKED : GOLD);
    } else {
        plaque((box_t){72, 193, 176, 35}, WOOD);
        shadow(160, 203, "等待房主开启下一局", PAPER);
    }
    border_rails(s, "金矿荣誉榜", s->save_failed ? "存储失败，本次成绩暂存内存" : "战绩已记录在本机矿工簿");
}

static void pause_menu(const screen_t *s)
{
    int hosting = direct_host(s);
    gm_rect(0, -gm_pad(), 320, 240 + 2 * gm_pad(), 0, 124);
    plaque((box_t){27, 49, 266, 149}, COAL);
    ribbon(160, 39, 139, s->local ? "暂停休息" : "房间菜单");
    middle(160, 77, s->local ? "矿车已停，等你回来" :
           hosting ? "你是房主，离开后房间关闭" : "联机仍在继续，离开将由电脑代班", CREAM);
    button(music, s->profile.music ? "音乐  开" : "音乐  关", WOOD);
    button(fx, s->profile.sounds ? "音效  开" : "音效  关", WOOD);
    button(leave, hosting ? "解散房间" : "离开对局", SCARLET);
    button(resume, "继续游戏", GOLD);
}

int view_hit(const screen_t *s, int x, int y)
{
    const snapshot_t *r = &s->current;
    if (s->menu) {
        if (inside(music, x, y)) return TOGGLE_MUSIC;
        if (inside(fx, x, y)) return TOGGLE_FX;
        if (inside(leave, x, y)) return LEAVE_ROOM;
        if (inside(resume, x, y)) return KEEP_PLAYING;
        return NONE;
    }
    switch (s->page) {
    case HOME_SCREEN: {
        static const int actions[] = {PRACTICE, SHARED, NETWORK, CLASSIC, GUIDE, STATS, TOGGLE_MUSIC};
        for (int i = 0; i < 7; ++i)
            if (inside(home_buttons[i], x, y)) return actions[i];
        break;
    }
    case NET_SCREEN:
        if (inside(direct_tab, x, y)) return USE_DIRECT;
        if (inside(server_tab, x, y)) return USE_SERVER;
        if (inside(create, x, y)) return CREATE_ROOM;
        if (inside(join, x, y)) return OPEN_CODE;
        if (!s->direct && inside(address, x, y)) return EDIT_ADDRESS;
        if (inside(back, x, y)) return CLOSE_SCREEN;
        break;
    case GUIDE_SCREEN:
    case STATS_SCREEN:
        if (inside(back, x, y)) return CLOSE_SCREEN;
        if (s->page == GUIDE_SCREEN) {
            if (inside(prev, x, y)) return PREV_GUIDE;
            if (inside(next, x, y)) return NEXT_GUIDE;
        } else if (inside((box_t){72, 198, 176, 30}, x, y)) return TOGGLE_FX;
        break;
    case CODE_SCREEN:
    case ADDRESS_SCREEN:
        if (inside(back, x, y)) return CLOSE_SCREEN;
        if (inside(clear, x, y)) return CLEAR;
        if (inside(erase, x, y)) return ERASE;
        if (inside(confirm, x, y)) return CONFIRM;
        if (s->page == ADDRESS_SCREEN && inside(colon, x, y)) return KEY_COLON;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 3; ++col)
                if (inside(key_cell(col, row), x, y)) return key_at(s->page, row, col);
        break;
    case CONNECT_SCREEN:
        if (inside(cancel, x, y)) return CLOSE_SCREEN;
        break;
    case ROOM_SCREEN:
        if (is_match(r->phase)) return inside(menu, x, y) ? PAUSE_MENU : NONE;
        if (inside(back, x, y)) return CLOSE_SCREEN;
        if (r->phase == LOBBY) {
            if (inside(launch, x, y)) return START_MATCH;
            for (int i = 0; i < 4; ++i)
                if (inside(slot_box(i), x, y)) return SLOT_1 + i;
            if (r->host != r->you) break;
            static const int changes[] = {NEXT_MODE, NEXT_ROUNDS, NEXT_TIME, NEXT_SKILL};
            for (int i = 0; i < 4; ++i)
                if (inside(rules[i], x, y)) return changes[i];
            if (r->mode == TEAMS && inside(pairs, x, y)) return NEXT_PAIRS;
        } else if (r->phase == BREAK) {
            for (int j = 0; j < 4; ++j) {
                if (inside(kit_box(j, 0), x, y)) return KIT_1 + j;
                if (s->local == 2 && inside(kit_box(j, 1), x, y)) return OTHER_1 + j;
                if (s->local != 2 && y >= 100 && y < 154 && x >= 6 + 78 * j && x < 80 + 78 * j)
                    return KIT_1 + j;
            }
        } else if (r->phase == FINAL && r->host == r->you) {
            if (inside(lobby, x, y)) return BACK_TO_LOBBY;
            if (inside(again, x, y)) return START_MATCH;
        }
        break;
    }
    return NONE;
}

void view_draw(const screen_t *s)
{
    switch (s->page) {
    case HOME_SCREEN: home_page(s); break;
    case NET_SCREEN: net_page(s); break;
    case CODE_SCREEN:
    case ADDRESS_SCREEN: edit_page(s); break;
    case GUIDE_SCREEN:
    case STATS_SCREEN: about_page(s); break;
    case CONNECT_SCREEN:
        backdrop();
        plaque((box_t){32, 48, 256, 150}, COAL);
        ribbon(160, 37, 146, s->reconnect ? "正在找回座位" : "正在连接");
        blit("miner_sheet.png", s->now / 180 % 3, 160, 76, 0, 16, 0);
        middle(160, 124, s->direct ? "正在连接局域网设备" : s->profile.address, HONEY);
        button(cancel, "取消", WOOD);
        border_rails(s, "矿区电报站", s->direct ? "请保持 Wi-Fi 连接" : "正在与房间服务联系");
        break;
    case ROOM_SCREEN:
        if (s->current.phase == LOBBY) lobby_page(s);
        else if (is_match(s->current.phase)) play_page(s);
        else if (s->current.phase == BREAK) gear_page(s);
        else standings(s);
        break;
    }
    if (s->menu) pause_menu(s);
    else if (s->notice) {
        int w = width_of(s->notice) + 20;
        int y = s->page == ROOM_SCREEN ? 164 : 210;
        slab((box_t){160 - w / 2, y, w, 21}, DARK);
        middle(160, y + 5, s->notice, HONEY);
    }
}
