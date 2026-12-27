/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "art.h"
#include "party_font.h"

const uint16_t player_colors[] = {TEAL, HONEY, PINK, RGB(179,195,255)};
const char *const ore_sprite[] = {
    0, "gold_mini.png", "gold_normal.png", "gold_normal_plus.png", "gold_big.png",
    "rock_mini.png", "rock_normal.png", "rock_big.png", "diamond.png",
    "question_bag.png", "mole_sheet.png", "mole_with_diamond_sheet.png",
    "skull.png", "bone.png", "tnt.png"
};
const char *const gear_sprite[] = {
    0, "strength_drink.png", "rock_collectors_book.png", "gem_polish.png", "dynamite.png"
};
const char *const gear_name[] = {"未选", "大力水", "石头书", "宝石蜡", "爆破包"};
const char *const gear_note[] = {
    "未选默认大力水", "收钩速度提高55%", "石头六倍钱，也算连击",
    "钻石多400，福袋保底500", "每轮有三支炸药"
};
const char *const mode_name[] = {"夺金赛", "合力运金", "双队对抗", "悬赏争夺"};

int inside(box_t a, int x, int y)
{
    return x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h;
}

static unsigned decode(const unsigned char **cursor)
{
    const unsigned char *p = *cursor;
    unsigned c = *p++;
    if (c >= 128) {
        int bytes = c >= 224 ? 2 : 1;
        c &= bytes == 2 ? 15 : 31;
        while (bytes-- > 0 && (*p & 192) == 128) c = (c << 6) | (*p++ & 63);
    }
    *cursor = p;
    return c;
}

int width_of(const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    int width = 0;
    while (*p) width += decode(&p) < 128 ? 6 : 12;
    return width;
}

static void put(int x, int y, const char *text, uint16_t color, int scale)
{
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        unsigned c = decode(&p);
        unsigned n = sizeof(party_codes) / sizeof(party_codes[0]), lo = 0, hi = n;
        if (c >= 32 && c < 127) lo = c - 32;
        else while (lo < hi) {
            unsigned i = (hi + lo) / 2;
            if (party_codes[i] < c) lo = i + 1;
            else hi = i;
        }
        int w = c < 128 ? 6 : 12;
        if (lo < n && c == party_codes[lo]) {
#ifdef PARTY_NATIVE_FONT
            if (scale != 1 || !gm_glyph_native(party_native[lo], x, y, w * 3 / 2, color))
#endif
                gm_glyph(party_rows[lo], x, y, w, scale, color);
        }
        x += w * scale;
    }
}

void label(int x, int y, const char *text, uint16_t color) { put(x, y, text, color, 1); }
void middle(int x, int y, const char *text, uint16_t color)
{
    label(x - width_of(text) / 2, y, text, color);
}
void shadow(int x, int y, const char *text, uint16_t color)
{
    int left = x - width_of(text) / 2;
    label(left + 1, y + 1, text, INK);
    label(left, y, text, color);
}
void headline(int x, int y, const char *text, uint16_t color)
{
    int left = x - width_of(text);
    put(left + 2, y + 2, text, INK, 2);
    put(left, y, text, color, 2);
}

void blit(const char *name, int frame, float x, float y, float angle, float ox, float oy)
{
    gm_blit(name, frame, x, y, angle, 1, 1, ox, oy);
}

void plain(const char *name, int x, int y) { blit(name, 0, x, y, 0, 0, 0); }

void icon(const char *name, int x, int y, int size)
{
    int w = gm_width(name), h = gm_height(name);
    if (!w || !h) return;
    float scale = (float)size / (w > h ? w : h);
    gm_blit(name, 0, x, y, 0, scale, scale, w * .5f, h * .5f);
}

/* A chamfered board built from three non-overlapping spans. */
void slab(box_t a, uint16_t color)
{
    gm_rect(a.x + 2, a.y, a.w - 4, 1, color, 255);
    gm_rect(a.x + 1, a.y + 1, a.w - 2, a.h - 2, color, 255);
    gm_rect(a.x + 2, a.y + a.h - 1, a.w - 4, 1, color, 255);
    gm_rect(a.x, a.y + 2, 1, a.h - 4, color, 255);
    gm_rect(a.x + a.w - 1, a.y + 2, 1, a.h - 4, color, 255);
}

static void rivet(int x, int y)
{
    gm_rect(x - 1, y - 1, 3, 4, INK, 255);
    gm_rect(x - 1, y - 1, 3, 3, BRASS, 255);
    gm_rect(x - 1, y - 1, 2, 1, CREAM, 255);
    gm_rect(x + 1, y + 1, 1, 1, COPPER, 255);
}

void plaque(box_t a, int style)
{
    static const uint16_t materials[][4] = {
        {BRASS, COPPER, GRAIN, OAK},
        {CREAM, HONEY, RGB(255,190,51), RGB(199,100,22)},
        {RGB(150,239,190), RGB(57,163,123), MINT, RGB(20,78,74)},
        {RGB(255,181,97), RGB(220,69,37), RED, RGB(104,27,22)},
        {COPPER, OAK, DARK, INK},
        {DIM, RGB(104,83,62), RGB(78,60,46), DARK}
    };
    const uint16_t *m = materials[style];
    int x = a.x, y = a.y, w = a.w, h = a.h;
    slab((box_t){x, y + 2, w, h - 1}, INK);
    slab(a, INK);
    slab((box_t){x + 1, y + 1, w - 2, h - 3}, m[3]);
    slab((box_t){x + 1, y + 1, w - 2, h - 5}, m[2]);
    gm_rect(x + 3, y + 1, w - 6, 2, m[0], 255);
    gm_rect(x + 2, y + 3, w - 4, 2, m[1], 255);
    gm_rect(x + 3, y + h - 5, w - 6, 1, m[1], 255);
    if (w > 94 && h >= 27) {
        rivet(x + 6, y + h / 2 - 1);
        rivet(x + w - 7, y + h / 2 - 1);
    }
}

void button(box_t a, const char *text, int style)
{
    plaque(a, style);
    int x = a.x + a.w / 2, y = a.y + (a.h - 12) / 2 - 1;
    if (style == GOLD) middle(x, y, text, INK);
    else shadow(x, y, text, style == LOCKED ? DIM : style == COAL ? CREAM : PAPER);
}

void ribbon(int x, int y, int width, const char *text)
{
    int left = x - width / 2, right = left + width;
    for (int i = 0; i < 18; ++i) {
        int cut = i < 9 ? i : 17 - i;
        gm_rect(left - 12 + cut, y + 7 + i, width + 24 - cut * 2, 1, i == 17 ? INK : RED, 255);
    }
    slab((box_t){left, y + 2, width, 21}, INK);
    slab((box_t){left + 1, y, width - 2, 20}, RGB(195,47,27));
    gm_rect(left + 2, y + 1, width - 4, 1, BRASS, 255);
    gm_rect(left + 2, y + 18, width - 4, 1, BRASS, 255);
    spark(left + 10, y + 10, 3, HONEY);
    spark(right - 11, y + 10, 3, HONEY);
    shadow(x, y + 4, text, PAPER);
}

void spark(int x, int y, int radius, uint16_t c)
{
    if (radius < 1) return;
    gm_rect(x, y - radius, 1, radius * 2 + 1, c, 255);
    gm_rect(x - radius, y, radius * 2 + 1, 1, c, 255);
    if (radius >= 3) gm_rect(x - 1, y - 1, 3, 3, PAPER, 255);
}

void crown(int x, int y)
{
    gm_rect(x - 6, y + 3, 13, 6, OAK, 255);
    for (int i = -5; i <= 5; ++i) {
        int offset = i < 0 ? -i : i;
        int h = 2 * (offset < 3 ? offset : 5 - offset);
        gm_rect(x + i, y + h, 1, 8 - h, HONEY, 255);
    }
    gm_rect(x - 1, y + 4, 3, 3, RED, 255);
    gm_rect(x - 5, y + 7, 11, 1, BRASS, 255);
}

void backdrop(void)
{
    plain("bg_shop.png", 0, 0);
    for (int y = 4; y < 240; y += 38)
        for (int i = 0; i < 7; ++i)
            gm_rect(i * 50 + 8 + (y + i * 17) % 26, y + i * 4, 1, 14 + (i * 31) % 17, OAK, 130);
    gm_rect(0, 0, 320, 2, INK, 255);
    gm_rect(0, 238, 320, 2, INK, 255);
}

static void string_lights(int x, int y, unsigned time)
{
    int last = y;
    for (int i = 0; i <= 8; ++i) {
        int at = y + (16 - (i - 4) * (i - 4)) * 3 / 4;
        if (i) gm_line(x + (i - 1) * 11, last, x + i * 11, at, COPPER, 255);
        last = at;
        if (!(i & 1)) continue;
        int light = x + i * 11;
        gm_rect(light - 1, at + 1, 3, 3, BRASS, 255);
        uint16_t color = i == 1 || i == 7 ? CORAL : HONEY;
        slab((box_t){light - 3, at + 3, 7, 6}, color);
        if ((time / 460 + i) % 5) gm_rect(light - 1, at + 4, 3, 3, PAPER, 255);
    }
}

void border_rails(const screen_t *s, const char *title, const char *tip)
{
    int pad = gm_pad();
    if (pad < 20) return;
    int y = -pad, mid = -pad / 2;
    gm_rect(0, y, 320, pad, DARK, 255);
    gm_rect(0, 240, 320, pad, DARK, 255);
    gm_rect(0, y, 320, 3, OAK, 255);
    gm_rect(0, -4, 320, 3, GRAIN, 255);
    gm_rect(0, -2, 320, 1, BRASS, 255);
    gm_rect(0, 241, 320, 3, GRAIN, 255);
    gm_rect(0, 241, 320, 1, BRASS, 255);
    if (pad >= 32) {
        string_lights(2, mid - 16, s->now);
        string_lights(230, mid - 16, s->now + 480);
        ribbon(160, mid - 11, 120, title);
    } else shadow(160, mid - 7, title, HONEY);
    if (!tip) return;
    int line = 240 + pad - 6;
    gm_rect(0, line, 320, 2, COPPER, 255);
    for (int x = 0; x < 320; x += 12) gm_rect(x, line + 2, 5, 3, OAK, 255);
    shadow(160, 240 + pad / 2 - 7, tip, CREAM);
    if (pad >= 32) {
        int x = 6 + (int)(s->now / 270 % 13);
        plain("gold_normal.png", x + 3, line - 22);
        for (int i = 0; i < 8; ++i)
            gm_rect(x + i / 3, line - 12 + i, 23 - 2 * (i / 3), 1, i % 3 ? GRAIN : BRASS, 255);
        for (int i = 0; i < 2; ++i) {
            slab((box_t){x + 3 + 11 * i, line - 6, 6, 6}, INK);
            gm_rect(x + 5 + 11 * i, line - 4, 2, 2, BRASS, 255);
        }
        plain("diamond.png", 293, line - 13);
        spark(303, line - 16, (s->now / 210) % 5, CREAM);
    }
}
