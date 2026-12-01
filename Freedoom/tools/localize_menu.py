"""Chinese labels and dialogs for the pinned DoomGeneric menu."""

import json
import re


LABELS = {
    "M_NGAME": "开始游戏",
    "M_OPTION": "设置",
    "M_LOADG": "读取存档",
    "M_SAVEG": "保存进度",
    "M_RDTHIS": "帮助",
    "M_QUITG": "退出游戏",
    "M_EPISOD": "选择章节",
    "M_EPI1": "第一章",
    "M_EPI2": "第二章",
    "M_EPI3": "第三章",
    "M_EPI4": "第四章",
    "M_NEWG": "开始游戏",
    "M_SKILL": "选择难度",
    "M_JKILL": "入门",
    "M_ROUGH": "简单",
    "M_HURT": "普通",
    "M_ULTRA": "困难",
    "M_NMARE": "噩梦",
    "M_OPTTTL": "设置",
    "M_ENDGAM": "结束本局",
    "M_MESSG": "游戏提示",
    "M_DETAIL": "画面细节",
    "M_SCRNSZ": "视野大小",
    "M_MSENS": "转向灵敏度",
    "M_SVOL": "音量设置",
    "M_SFXVOL": "音效音量",
    "M_MUSVOL": "音乐音量",
    "M_GDHIGH": "高",
    "M_GDLOW": "低",
    "M_MSGOFF": "关",
    "M_MSGON": "开",
}

DIALOGS = {
    "LOADNET": "联机游戏中不能读取存档\n按确认键返回",
    "SAVEDEAD": "当前无法保存进度\n按确认键返回",
    "QLOADNET": "联机游戏中不能快速读取\n按确认键返回",
    "QSAVESPOT": "还没有快速存档\n按确认键返回",
    "NEWGAME": "联机游戏中不能开始新游戏\n按确认键返回",
    "NIGHTMARE": "开始噩梦难度？\n确认开始，菜单键取消",
    "SWSTRING": "该版本只包含第一章\n按确认键返回",
    "NETEND": "联机游戏中不能结束本局\n按确认键返回",
    "ENDGAME": "结束本局并返回标题？\n确认结束，菜单键取消",
}

MENU_HELPERS = r"""
int freedoom_zh_width(const char *utf8);
void freedoom_zh_draw(int x, int y, const char *utf8, unsigned char palette_index);

// Indexed colors from the Freedoom PLAYPAL, so damage and item flashes
// keep affecting the entire original framebuffer in the same way.
enum { MENU_ZH_SHADOW = 0, MENU_ZH_INK = 4, MENU_ZH_ACCENT = 248 };

static void aster_menu_text(int x, int y, const char *text, unsigned char color)
{
    freedoom_zh_draw(x + 1, y + 1, text, MENU_ZH_SHADOW);
    freedoom_zh_draw(x, y, text, color);
}

static void aster_menu_patch(int x, int y, char *name, unsigned char color)
{
    static const struct { const char *lump; const char *label; } labels[] = {
/* ZH_LABELS */
    };
    for (unsigned i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
        if (!strcmp(name, labels[i].lump)) {
            aster_menu_text(x, y, labels[i].label, color);
            return;
        }
    }
    V_DrawPatchDirect(x, y, W_CacheLumpName(name, PU_CACHE));
}

static void aster_menu_save_name(int x, int y, char *name)
{
    if (!strcmp(name, EMPTYSTRING))
        aster_menu_text(x, y - 3, "空存档", MENU_ZH_INK);
    else
        M_WriteText(x, y, name);
}

static int aster_menu_dialog(const char *message)
{
    int translated = 0;
    int lines = 1;
    for (const unsigned char *p = (const unsigned char *)message; *p; ++p) {
        if (*p >= 0x80)
            translated = 1;
        if (*p == '\n')
            ++lines;
    }
    if (!translated)
        return 0;

    int y = (SCREENHEIGHT - 16 * lines) / 2;
    for (const char *start = message; *start; ) {
        const char *end = strchr(start, '\n');
        const size_t length = end ? (size_t)(end - start) : strlen(start);
        char line[160];
        if (length < sizeof(line)) {
            memcpy(line, start, length);
            line[length] = '\0';
            const int x = (SCREENWIDTH - freedoom_zh_width(line)) / 2;
            aster_menu_text(x, y, line, MENU_ZH_INK);
        }
        if (!end)
            break;
        start = end + 1;
        y += 16;
    }
    return 1;
}
"""


def replace_once(text: str, old: str, new: str) -> str:
    if text.count(old) != 1:
        raise ValueError(f"Unexpected DoomGeneric menu source near {old.splitlines()[0]}")
    return text.replace(old, new, 1)


def c_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=False)


def localize_menu(text: str) -> str:
    labels = "\n".join(f"        {{ {c_string(lump)}, {c_string(label)} }},"
                       for lump, label in LABELS.items())
    helpers = MENU_HELPERS.replace("/* ZH_LABELS */", labels)
    declarations = "void M_ClearMenus (void);"
    text = replace_once(text, declarations, declarations + "\n" + helpers)

    # Keep the original column and row coordinates, skull, thermometers,
    # title logo, help illustrations and slot borders.
    inline_labels = r'"M_(?:LOADG|SAVEG|SVOL|NEWG|SKILL|EPISOD|OPTTTL)"'
    names = inline_labels + r"|detailNames\[detailLevel\]|msgNames\[showMessages\]"
    heading = (r"V_DrawPatchDirect\s*\(\s*([^,\n]+),\s*([^,\n]+),\s*"
               rf"W_CacheLumpName\(DEH_String\(({names})\),\s*PU_CACHE\)\);")
    text, headings = re.subn(
        heading,
        lambda match: (f"aster_menu_patch({match[1].strip()}, {match[2].strip()}, "
                       f"DEH_String({match[3]}), MENU_ZH_ACCENT);"),
        text,
    )
    if headings != 9:
        raise ValueError(f"Expected 9 DoomGeneric menu headings, got {headings}")

    text = replace_once(text, "V_DrawPatchDirect (x, y, W_CacheLumpName(name, PU_CACHE));",
                        "aster_menu_patch(x, y, name, (int)i == itemOn ? MENU_ZH_ACCENT : MENU_ZH_INK);")
    save_name = "M_WriteText(LoadDef.x,LoadDef.y+LINEHEIGHT*i,savegamestrings[i]);"
    if text.count(save_name) != 2:
        raise ValueError("Expected both DoomGeneric save and load label renderers")
    text = text.replace(save_name, "aster_menu_save_name(LoadDef.x, LoadDef.y + LINEHEIGHT*i, savegamestrings[i]);")

    for name, value in DIALOGS.items():
        text = replace_once(text, f"M_StartMessage(DEH_String({name}),", f"M_StartMessage({c_string(value)},")

    text = replace_once(text, "char    tempstring[80];", "char    tempstring[128];")
    for name, value in (("QSPROMPT", "覆盖快速存档？\n%s\n确认覆盖，菜单键取消"),
                        ("QLPROMPT", "读取快速存档？\n%s\n确认读取，菜单键取消")):
        text = replace_once(text, f"DEH_snprintf(tempstring, 80, {name}, savegamestrings[quickSaveSlot]);",
                            f"M_snprintf(tempstring, sizeof(tempstring), {c_string(value)}, savegamestrings[quickSaveSlot]);")

    begin = text.index("static char *M_SelectEndMessage(void)")
    end = text.index("void M_ChangeSensitivity(int choice)\n{", begin)
    text = text[:begin] + """void M_QuitDOOM(int choice)
{
    (void)choice;
    M_StartMessage("退出游戏？\\n确认退出，菜单键取消", M_QuitResponse, true);
}


""" + text[end:]
    text = replace_once(text, "char\tendstring[160];\n", "")

    text = replace_once(text, "    messageString = string;", r"""    if (!strcmp(string, "SAVE FAILED\nPRESS OK"))
        string = "存档失败\n按确认键返回";
    messageString = string;""")
    return replace_once(text, "    if (messageToPrint)\n    {\n\tstart = 0;", """    if (messageToPrint)
    {
        if (aster_menu_dialog(messageString))
            return;
        start = 0;""")
