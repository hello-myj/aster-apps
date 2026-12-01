"""Localize the Phase 1 campaign's on-screen text in the Aster source overlay.

Map names and finale translations follow Freedoom 0.13.0's BSD-licensed
DEHACKED catalog. Engine patches, timers and gameplay data stay in place.
"""

import json
from pathlib import Path


CAMPAIGN_SOURCES = ("hu_lib.c", "hu_stuff.c", "wi_stuff.c", "f_finale.c")

MAP_NAMES = (
    (
        "外围监狱", "通讯中心", "废物处理站", "补给仓库", "军械库",
        "训练设施", "外星生物材料实验室", "前哨采石场", "营养循环设施",
    ),
    (
        "元素之门", "变形装置", "收复的设施", "淹没的基地", "地下枢纽",
        "隐蔽区域", "控制园区", "收容室", "三十一号堡垒",
    ),
    (
        "失落之地", "地热隧道", "献祭堡垒", "献祭神殿", "炼狱圣地",
        "岩浆侵入区", "无悔", "古老巢穴", "与悲伤相识",
    ),
    (
        "维修区", "研究园区", "中央计算中心", "水培设施", "工程站",
        "指挥中心", "废物处理站", "发射舱", "作业区",
    ),
)

# Avoid HUD line truncation. Doom stores up to 80 UTF-8 bytes per message
# in its existing single-line display buffer.
HUD_MESSAGES = {
    "GOTARMOR": "穿上力场背心",
    "GOTMEGA": "穿上强化力场护甲",
    "GOTHTHBONUS": "生命值提升",
    "GOTARMBONUS": "护甲值提升",
    "GOTSTIM": "获得生命补给",
    "GOTMEDINEED": "获得急需的大型生命补给",
    "GOTMEDIKIT": "获得大型生命补给",
    "GOTSUPER": "灵质能量激增",
    "GOTBLUECARD": "获得蓝色门禁卡",
    "GOTYELWCARD": "获得黄色门禁卡",
    "GOTREDCARD": "获得红色门禁卡",
    "GOTBLUESKUL": "获得蓝色骷髅钥匙",
    "GOTYELWSKUL": "获得黄色骷髅钥匙",
    "GOTREDSKULL": "获得红色骷髅钥匙",
    "GOTINVUL": "进入无敌状态",
    "GOTBERSERK": "进入狂暴状态",
    "GOTINVIS": "进入隐身状态",
    "GOTSUIT": "穿上救援防护服",
    "GOTMAP": "获得区域地图",
    "GOTVISOR": "戴上夜视护目镜",
    "GOTMSPHERE": "负熵能量激增",
    "GOTCLIP": "获得子弹",
    "GOTCLIPBOX": "获得一盒子弹",
    "GOTROCKET": "获得一枚导弹",
    "GOTROCKBOX": "获得一箱导弹",
    "GOTCELL": "获得能量补给",
    "GOTCELLBOX": "获得大型能量补给",
    "GOTSHELLS": "获得霰弹枪弹药",
    "GOTSHELLBOX": "获得一盒霰弹枪弹药",
    "GOTBACKPACK": "获得弹药背包",
    "GOTBFG9000": "获得 SKAG 1337",
    "GOTCHAINGUN": "获得转管机枪",
    "GOTCHAINSAW": "获得电锯",
    "GOTLAUNCHER": "获得导弹发射器",
    "GOTPLASMA": "获得极性能量武器",
    "GOTSHOTGUN": "获得泵动霰弹枪",
    "GOTSHOTGUN2": "获得双管霰弹枪",
    "PD_BLUEO": "启动装置需要蓝色钥匙",
    "PD_REDO": "启动装置需要红色钥匙",
    "PD_YELLOWO": "启动装置需要黄色钥匙",
    "PD_BLUEK": "开门需要蓝色钥匙",
    "PD_REDK": "开门需要红色钥匙",
    "PD_YELLOWK": "开门需要黄色钥匙",
    "MSGOFF": "已关闭游戏提示",
    "MSGON": "已打开游戏提示",
    "GGSAVED": "存档成功",
    "AMSTR_FOLLOWON": "地图跟随已开启",
    "AMSTR_FOLLOWOFF": "地图跟随已关闭",
    "AMSTR_GRIDON": "地图网格已开启",
    "AMSTR_GRIDOFF": "地图网格已关闭",
    "AMSTR_MARKEDSPOT": "已标记位置",
    "AMSTR_MARKSCLEARED": "已清除所有标记",
    "STSTR_MUS": "已切换音乐",
    "STSTR_NOMUS": "无法选择该曲目",
    "STSTR_DQDON": "无敌模式已开启",
    "STSTR_DQDOFF": "无敌模式已关闭",
    "STSTR_KFAADDED": "获得全部弹药和钥匙",
    "STSTR_FAADDED": "获得全部弹药",
    "STSTR_NCON": "穿墙模式已开启",
    "STSTR_NCOFF": "穿墙模式已关闭",
    "STSTR_BEHOLDX": "能力状态已切换",
    "STSTR_CHOPPERS": "获得电锯",
    "STSTR_CLEV": "正在切换关卡",
    '"screen shot"': "已截图",
    '"SAVE FAILED"': "存档失败",
}

FINALES = (
    (
        "你终于逃出了那座可怕的前哨站。",
        "但你仍困在这颗荒凉的星球上。",
        "AGM 和它们骇人的实验体也在这里。",
        "别去想它们原本想把你变成什么。",
        "",
        "要回地球，你得找到一艘能飞的星舰。",
        "最有希望的是它们最初把你带到的设施。",
        "正是在那里，它们给了你这股力量。",
        "噩梦也从那里开始。",
        "",
        "偏偏在你准备突袭军事实验室时，",
        "传送装置出了故障，弄丢了你的装备。",
    ),
    (
        "巨兽接连倒下，躯体一点点散开。",
        "太空港现在归你了。",
        "",
        "发射舱空无一舰，只剩巨大的传送台。",
        "它只允许少量无机物通行，目的地固定。",
        "",
        "看名字，那里多半是 AGM 在这片偏远星团",
        "新建的舰船枢纽。它们欠你的可不止一艘船。",
        "既然如此，星际劫船也算自己执法了吧。",
        "",
        "你踏上传送台，身影慢慢消失。",
        "下一站：地平线。",
    ),
    (
        "那怪物轰然炸开，化为乌有。",
        "它究竟是什么东西？",
        "",
        "阴影渐渐盖住这颗红色星球。",
        "你意识到自己被困在了这里。",
        "好在这片荒地比原来的牢房宽敞。",
        "",
        "你愤然踢向尸体，第二脚踢出一个遥控器。",
        "按下按钮，地面裂开，露出一座传送台。",
        "遥控器上写着：前往双重冲击。",
        "",
        "不管那是哪里，愿有神明听见你的祈愿，",
        "让另一头至少有一艘能飞的船。",
    ),
    (
        "上方的压制火力还在响，幸存者匆忙撤离。",
        "发射程序已经无法停止。即使现在杀了你，",
        "他们也只会落得在太空中漂流等死。",
        "",
        "五十九，五十八，五十七……",
        "你陷进驾驶座。自动广播像天使的声音，",
        "将你从这颗该死的星球上送走。",
        "",
        "舰身轰鸣。起飞那刻，你想起了地球。",
        "但愿 AGM 找不到你。它们还要应付这场",
        "失控的灾难，应该能给你争取一些时间。",
        "",
        "目的地：地球！",
    ),
)


def _replace_once(text: str, anchor: str, replacement: str) -> str:
    if text.count(anchor) != 1:
        raise ValueError(f"Unexpected Freedoom campaign anchor: {anchor!r}")
    return text.replace(anchor, replacement, 1)


def _literal(value: str) -> str:
    return json.dumps(value, ensure_ascii=False)


def _localize_hud_font(text: str) -> str:
    marker = "\nvoid HUlib_init(void)"
    text = _replace_once(text, marker, """
void freedoom_zh_draw(int x, int y, const char *utf8, unsigned char palette_index);

static boolean AsterHUIsUtf8(const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    for (; *p; ++p)
        if (*p >= 0xc2 && *p <= 0xf4 && (p[1] & 0xc0) == 0x80)
            return true;
    return false;
}
""" + marker)
    draw = "    // draw the new stuff\n    x = l->x;"
    text = _replace_once(text, draw, """    if (!drawcursor && AsterHUIsUtf8(l->l)) {
        freedoom_zh_draw(l->x, l->y, l->l, 4);
        return;
    }

""" + draw)
    erase = "\tlh = SHORT(l->f[0]->height) + 1;"
    return _replace_once(text, erase, erase + """
        if (lh < 12 && AsterHUIsUtf8(l->l))
            lh = 12;""")


def _localize_hud(text: str) -> str:
    if any(len(label.encode("utf-8")) > 80 for label in HUD_MESSAGES.values()):
        raise ValueError("Translated Freedoom HUD message exceeds HU_MAXLINELENGTH")
    names = "\n".join(
        "    {" + ", ".join(_literal(f"E{episode}M{slot} {_name}")
                           for slot, _name in enumerate(maps, 1)) + "},"
        for episode, maps in enumerate(MAP_NAMES, 1)
    )
    messages = "\n".join(f"    {{{original}, {_literal(translated)}}},"
                         for original, translated in HUD_MESSAGES.items())
    marker = '#include "sounds.h"\n'
    text = _replace_once(text, marker, marker + """

#include <string.h>

void freedoom_zh_draw(int x, int y, const char *utf8, unsigned char palette_index);

static const char *const aster_map_names[4][9] = {
""" + names + """
};

const char *freedoom_zh_map_title(int episode, int map)
{
    if (episode < 1 || episode > 4 || map < 1 || map > 9)
        return NULL;
    return aster_map_names[episode - 1][map - 1];
}

static const struct {
    const char *original;
    char *translated;
} aster_hud_messages[] = {
""" + messages + """
};

static char *AsterHUTranslation(char *message)
{
    unsigned i;
    for (i = 0; i < sizeof(aster_hud_messages) / sizeof(aster_hud_messages[0]); ++i) {
        if (!strcmp(message, DEH_String(aster_hud_messages[i].original)))
            return aster_hud_messages[i].translated;
    }
    const char *marked = DEH_String(AMSTR_MARKEDSPOT);
    const size_t prefix = strlen(marked);
    if (!strncmp(message, marked, prefix) && message[prefix] == ' ') {
        static char translation[40];
        M_snprintf(translation, sizeof(translation), "已标记位置 %s", message + prefix + 1);
        return translation;
    }
    return message;
}
""")
    text = _replace_once(text, "    if (automapactive)\n\tHUlib_drawTextLine(&w_title, false);",
                         """    if (automapactive) {
        const char *title = gamemode == commercial ? NULL : freedoom_zh_map_title(gameepisode, gamemap);
        if (title)
            freedoom_zh_draw(2, 154, title, 4);
        else
            HUlib_drawTextLine(&w_title, false);
    }""")
    return _replace_once(text, "HUlib_addMessageToSText(&w_message, 0, plr->message);",
                         "HUlib_addMessageToSText(&w_message, 0, AsterHUTranslation(plr->message));")


def _localize_intermission(text: str) -> str:
    marker = '// Draws "<Levelname> Finished!"'
    text = _replace_once(text, marker, """
int freedoom_zh_width(const char *utf8);
void freedoom_zh_draw(int x, int y, const char *utf8, unsigned char palette_index);
const char *freedoom_zh_map_title(int episode, int map);

static void AsterWICenter(int y, const char *text)
{
    freedoom_zh_draw((SCREENWIDTH - freedoom_zh_width(text)) / 2, y, text, 4);
}

static boolean AsterWIDrawHeading(int map, boolean entering)
{
    const char *title = gamemode == commercial ? NULL : freedoom_zh_map_title(wbs->epsd + 1, map + 1);
    if (!title)
        return false;
    AsterWICenter(WI_TITLEY, entering ? "即将进入" : title);
    AsterWICenter(WI_TITLEY + 16, entering ? title : "已完成");
    return true;
}

""" + marker)
    for fn, index, entering in (("LF", "last", "false"), ("EL", "next", "true")):
        init = f"void WI_draw{fn}(void)\n{{\n    int y = WI_TITLEY;"
        text = _replace_once(text, init, init +
                             f"\n\n    if (AsterWIDrawHeading(wbs->{index}, {entering}))\n        return;")
    for old, coords, label in (
        ("kills", "SP_STATSX, SP_STATSY", "击杀"),
        ("items", "SP_STATSX, SP_STATSY+lh", "道具"),
        ("sp_secret", "SP_STATSX, SP_STATSY+2*lh", "秘密"),
        ("timepatch", "SP_TIMEX, SP_TIMEY", "用时"),
        ("par", "SCREENWIDTH/2 + SP_TIMEX, SP_TIMEY", "目标"),
    ):
        text = _replace_once(text, f"V_DrawPatch({coords}, {old});",
                             f"freedoom_zh_draw({coords}, {_literal(label)}, 4);")
    return text


def _localize_finale(text: str) -> str:
    for story in FINALES:
        if len(story) > 13 or any(len(line) > 25 or len(line.encode("utf-8")) > 96 for line in story):
            raise ValueError("Freedoom finale exceeds the 320×200 text bounds")
    stories = "\n\n".join("    " + _literal("\n".join(story)) + "," for story in FINALES)
    marker = "void F_TextWrite (void)\n{"
    text = _replace_once(text, marker, """
void freedoom_zh_draw(int x, int y, const char *utf8, unsigned char palette_index);

static const char *const aster_finales[] = {
""" + stories + """
};

// Show one UTF-8 code point at a time, scaled to the original reveal
// duration. F_Ticker still owns all scene changes and music timing.
static void AsterFDrawText(const char *story, size_t original_visible)
{
    const size_t original_size = strlen(finaletext);
    const unsigned char *p = (const unsigned char *)story;
    size_t chars = 0;
    for (; *p; ++p)
        if ((*p & 0xc0) != 0x80)
            ++chars;

    size_t remaining = original_size && original_visible < original_size
                       ? original_visible * chars / original_size : chars;
    char line[97];
    size_t used = 0;
    int y = 10;
    p = (const unsigned char *)story;
    while (*p && remaining && y + 12 <= SCREENHEIGHT) {
        if (*p == '\\n') {
            line[used] = '\\0';
            freedoom_zh_draw(10, y, line, 4);
            used = 0;
            y += 14;
            ++p;
        } else {
            const unsigned char *end = p + 1;
            while ((*end & 0xc0) == 0x80)
                ++end;
            size_t bytes = (size_t)(end - p);
            if (used + bytes >= sizeof(line))
                break;
            memcpy(line + used, p, bytes);
            used += bytes;
            p = end;
        }
        --remaining;
    }
    if (used && y + 12 <= SCREENHEIGHT) {
        line[used] = '\\0';
        freedoom_zh_draw(10, y, line, 4);
    }
}

""" + marker)
    reveal = "    if (count < 0)\n\tcount = 0;\n    for ( ; count ; count-- )"
    return _replace_once(text, reveal, """    if (count < 0)
\tcount = 0;
    if (logical_gamemission == doom && gameepisode >= 1 && gameepisode <= 4) {
        AsterFDrawText(aster_finales[gameepisode - 1], (size_t)count);
        return;
    }
    for ( ; count ; count-- )""")


def localize_campaign_source(name: str, text: str) -> str:
    """Return the Aster-localized overlay for one upstream translation unit."""
    transform = {
        "hu_lib.c": _localize_hud_font,
        "hu_stuff.c": _localize_hud,
        "wi_stuff.c": _localize_intermission,
        "f_finale.c": _localize_finale,
    }.get(Path(name).name)
    return transform(text) if transform else text
