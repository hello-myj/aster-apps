"""Compile data/*.json into src/data/data_gen.{h,c}.

The game never parses JSON at runtime: every table becomes a const array and
every key becomes an enum constant, so game code refers to content by name.

    python tools/compile_data.py            # reads data/, writes src/data/
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Canonical stat list. Chips, character passives and base upgrades all add into
# one CnStats, so every modifier in the game speaks the same vocabulary.
STATS = [
    "dmg_pct", "rate_pct", "crit_pct", "pierce", "execute_pct", "first_pct", "fever_pct",
    "hp_flat", "clear_heal", "armor_pct", "ward", "thorns", "revive", "dash_guard_pct",
    "move_pct", "dash_cd_pct", "dash_charge", "dash_trail", "dash_dist_pct", "pickup_pct",
    "pigment_pct", "discount_pct", "luck", "reroll", "clear_pigment", "bounty_pct",
    "break_pct", "stun_ms", "break_dash", "break_nova", "seep_pct", "prism_pct", "resist_pct",
    "skill_cd_pct", "break_skill_ms", "heal_pct", "map_reveal", "combo_pct",
    "start_heal", "start_pigment", "chip_slot", "weapon_level",
]

HUES = ["none", "cyan", "magenta", "yellow", "green", "orange", "purple"]
ENEMY_MOVES = ["chase", "swarm", "keep", "orbit", "still", "dash", "wander", "blink"]
ENEMY_ATKS = ["none", "shot", "spread", "lob", "laser", "summon", "mine", "field", "sigil",
              "shield_ally", "drain", "slam", "call", "flame", "mirror", "blast"]
BOSS_PATTERNS = ["ring", "fan", "stream", "spiral", "wall", "charge", "slam", "laser",
                 "mines", "summon", "shift", "bolt"]
SKILLS = ["afterimage", "spin", "turrets", "hook", "mist", "phase"]
CHIP_CATS = ["atk", "def", "mov", "eco", "chr", "spc"]


def ident(prefix: str, key: str) -> str:
    out = "".join(ch if ch.isalnum() else "_" for ch in key).upper()
    return f"{prefix}{out}"


def cstr(text: str) -> str:
    out = []
    for ch in text:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ord(ch) < 0x20:
            out.append(f"\\x{ord(ch):02x}")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def load(name: str) -> dict:
    return json.loads((ROOT / "data" / name).read_text(encoding="utf-8"))


def enum_block(name: str, prefix: str, keys: list[str]) -> list[str]:
    lines = [f"typedef enum {{"]
    for i, key in enumerate(keys):
        lines.append(f"    {ident(prefix, key)} = {i},")
    lines.append(f"    {name}_COUNT = {len(keys)}")
    lines.append("} " + name + ";")
    return lines


def stats_init(mods: dict, where: str) -> str:
    if not mods:
        return "{0}"
    unknown = [k for k in mods if k not in STATS]
    if unknown:
        raise SystemExit(f"{where}: unknown stat(s) {unknown}")
    parts = []
    for stat in STATS:
        if stat in mods:
            parts.append(f".{stat} = {int(mods[stat])}")
    return "{" + ", ".join(parts) + "}"


EVENT_EFFECTS = ["none", "pigment", "hp", "maxhp", "chip", "weapon_level", "reroll",
                 "heal_item", "dmg_pct", "elite"]
ACH_STATS = ["kills", "breaks", "runs", "wins", "deaths", "pigment_total", "district_clear",
             "endless_depth", "chips_owned", "weapons_owned", "endings", "cg_seen", "boss_seen",
             "enemy_seen", "combo", "upgrades", "revives", "no_hit_boss"]


def load_optional(data_dir: Path, name: str, key: str) -> list:
    path = data_dir / name
    if not path.exists():
        return []
    return json.loads(path.read_text(encoding="utf-8")).get(key, [])


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", default=str(ROOT / "data"))
    parser.add_argument("--out", default=str(ROOT / "src" / "data"))
    args = parser.parse_args()
    data_dir = Path(args.data)
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    def load(name: str) -> dict:
        return json.loads((data_dir / name).read_text(encoding="utf-8"))

    weapons = load("weapons.json")["weapons"]
    chips = load("chips.json")["chips"]
    enemies = load("enemies.json")["enemies"]
    bosses = load("bosses.json")["bosses"]
    chars = load("characters.json")["characters"]
    districts = load("districts.json")["districts"]
    upgrades = load("upgrades.json")["upgrades"]
    events = load_optional(data_dir, "events.json", "events")
    achievements = load_optional(data_dir, "achievements.json", "achievements")
    story = load_optional(data_dir, "story.json", "segments")

    weapon_kinds = sorted({w["kind"] for w in weapons})
    weapon_index = {w["key"]: i for i, w in enumerate(weapons)}
    enemy_index = {e["key"]: i for i, e in enumerate(enemies)}
    boss_index = {b["key"]: i for i, b in enumerate(bosses)}
    char_index = {c["key"]: i for i, c in enumerate(chars)}

    h: list[str] = []
    c: list[str] = []

    h += ["/* Generated by tools/compile_data.py - do not edit. */",
          "#ifndef CN_DATA_GEN_H", "#define CN_DATA_GEN_H", "",
          "#include <stdint.h>", "", "/* --- shared vocabulary --- */"]
    h += enum_block("CnHue", "CN_HUE_", HUES)
    h += enum_block("CnWeaponKind", "CN_WK_", weapon_kinds)
    h += enum_block("CnEnemyMove", "CN_EM_", ENEMY_MOVES)
    h += enum_block("CnEnemyAtk", "CN_EA_", ENEMY_ATKS)
    h += enum_block("CnBossPatternType", "CN_BP_", BOSS_PATTERNS)
    h += enum_block("CnSkill", "CN_SK_", SKILLS)
    h += enum_block("CnChipCat", "CN_CAT_", CHIP_CATS)
    h += ["", "typedef struct {"]
    h += [f"    int16_t {s};" for s in STATS]
    h += ["} CnStats;", ""]
    h += ["/* --- content keys --- */"]
    h += enum_block("CnWeaponId", "CN_WPN_", [w["key"] for w in weapons])
    h += enum_block("CnChipId", "CN_CHIP_", [c["key"] for c in chips])
    h += enum_block("CnEnemyId", "CN_EN_", [e["key"] for e in enemies])
    h += enum_block("CnBossId", "CN_BOSS_", [b["key"] for b in bosses])
    h += enum_block("CnCharId", "CN_CHAR_", [c["key"] for c in chars])
    h += enum_block("CnDistrictId", "CN_DIST_", [d["key"] for d in districts])
    h += enum_block("CnUpgradeId", "CN_UPG_", [u["key"] for u in upgrades])
    h += enum_block("CnEventEffect", "CN_EE_", EVENT_EFFECTS)
    h += enum_block("CnAchStat", "CN_AS_", ACH_STATS)
    h += enum_block("CnStoryId", "CN_ST_", [s["key"] for s in story] or ["__none"])
    h += [f"#define CN_EVENT_COUNT {max(1, len(events))}",
          f"#define CN_ACH_COUNT {max(1, len(achievements))}",
          "#define CN_WEAPON_COUNT CnWeaponId_COUNT",
          "#define CN_CHIP_COUNT CnChipId_COUNT",
          "#define CN_ENEMY_COUNT CnEnemyId_COUNT",
          "#define CN_BOSS_COUNT CnBossId_COUNT",
          "#define CN_CHAR_COUNT CnCharId_COUNT",
          "#define CN_DISTRICT_COUNT CnDistrictId_COUNT",
          "#define CN_UPGRADE_COUNT CnUpgradeId_COUNT",
          "#define CN_STORY_COUNT CnStoryId_COUNT"]
    h += ["", "/* --- asset ids: pack order is fixed by tools/build_assets.py --- */"]
    h += enum_block("CnSpriteId", "CN_SPR_",
                    [f"player_{c['key']}_{f}" for c in chars for f in ("idle0", "idle1", "atk")]
                    + [f"enemy_{e['key']}_{f}" for e in enemies for f in (0, 1)]
                    + [f"boss_{b['key']}_{f}" for b in bosses for f in (0, 1)])
    h += enum_block("CnIconId", "CN_ICO_",
                    [f"weapon_{w['key']}" for w in weapons]
                    + [f"chip_{c['key']}" for c in chips]
                    + [f"item_{k}" for k in ("heal", "pigment", "reroll", "key", "bomb")]
                    + [f"ui_{k}" for k in ("heart", "shield", "dash", "skill", "pause", "swap",
                                           "coin", "lock", "star", "check", "arrow_l", "arrow_r",
                                           "arrow_u", "arrow_d", "skull", "boss", "shop", "rest",
                                           "event", "chest", "elite", "unknown", "map")]
                    + [f"node_{k}" for k in ("battle", "elite", "chest", "shop", "rest", "event",
                                             "boss", "start")])
    tile_names = [f"d{d}_{n}" for d in range(1, 7)
                  for n in ("floor0", "floor1", "floor2", "floor3", "wall_top0", "wall_top1",
                            "wall_face0", "wall_face1", "pillar", "hazard", "deco0", "deco1",
                            "deco2")] + ["void"]
    h += enum_block("CnTileId", "CN_TILE_", tile_names)
    h += ["#define CN_TILE_COUNT_PER_SET 13",
          "#define CN_TILE_SET(d) (((d) - 1) * CN_TILE_COUNT_PER_SET)   /* d = 1..6 */",
          "#define CN_TILE_FLOOR(d, v) (CN_TILE_SET(d) + (v))        /* v = 0..3 */",
          "#define CN_TILE_WALL_TOP(d, v) (CN_TILE_SET(d) + 4 + (v))  /* v = 0..1 */",
          "#define CN_TILE_WALL_FACE(d, v) (CN_TILE_SET(d) + 6 + (v)) /* v = 0..1 */",
          "#define CN_TILE_PILLAR(d) (CN_TILE_SET(d) + 8)",
          "#define CN_TILE_HAZARD(d) (CN_TILE_SET(d) + 9)",
          "#define CN_TILE_DECO(d, v) (CN_TILE_SET(d) + 10 + (v))     /* v = 0..2 */"]
    h += enum_block("CnPropId", "CN_PROP_",
                    ["crate", "barrel", "terminal", "chest_closed", "chest_open", "shop", "rift0",
                     "rift1", "door_closed", "door_open", "door_boss", "rest", "event", "exit",
                     "pick_pigment", "pick_heal", "pick_chip", "pick_weapon", "pick_key"])
    h += enum_block("CnBgId", "CN_BG_",
                    ["title", "hub", "district1", "district2", "district3", "district4",
                     "district5", "boss", "ending"])
    h += enum_block("CnPortraitId", "CN_PORTRAIT_", [f"{c['key']}" for c in chars])
    h += enum_block("CnCgId", "CN_CG_", [f"{i:02d}" for i in range(1, 13)])
    h += ["", "/* --- tables --- */",
          "typedef struct {",
          "    const char *key;",
          "    const char *name;",
          "    const char *desc;",
          "    uint8_t hue;",
          "    uint8_t kind;",
          "    uint8_t tier;",
          "    int16_t dmg;",
          "    int16_t cd;",
          "    int16_t speed;",
          "    int16_t count;",
          "    int16_t spread;",
          "    int16_t pierce;",
          "    int16_t range;",
          "    int16_t radius;",
          "} CnWeaponDef;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *name;",
          "    const char *desc;",
          "    uint8_t cat;",
          "    uint8_t rarity;",
          "    int16_t price;",
          "    CnStats stats;",
          "} CnChipDef;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *name;",
          "    const char *desc;",
          "    uint8_t size;",
          "    uint8_t tier;",
          "    uint8_t elite;",
          "    int32_t hp;",
          "    int16_t speed;",
          "    int16_t touch;",
          "    int16_t pigment;",
          "    uint8_t move;",
          "    uint8_t atk;",
          "    int16_t cd;",
          "    int16_t range;",
          "    int16_t proj;",
          "    int16_t count;",
          "    int16_t spread;",
          "    int16_t shield;      /* shield chance in percent */",
          "} CnEnemyDef;",
          "",
          "typedef struct {",
          "    uint8_t type;",
          "    int16_t count;",
          "    int16_t spread;",
          "    int16_t speed;",
          "    int16_t dmg;",
          "    uint8_t enemy;       /* CN_EN_* for summon */",
          "} CnBossPattern;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *name;",
          "    const char *title;",
          "    const char *desc;",
          "    uint8_t district;",
          "    int32_t hp;",
          "    uint8_t phase_count;",
          "    uint8_t phase_len[4];",
          "    const CnBossPattern *patterns;",
          "} CnBossDef;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *code;",
          "    const char *name;",
          "    const char *bio;",
          "    const char *skill_name;",
          "    const char *skill_desc;",
          "    const char *passive;",
          "    uint8_t hue;",
          "    uint8_t skill;",
          "    int16_t hp;",
          "    int16_t speed;",
          "    int16_t skill_cd;",
          "    uint8_t starters[3];",
          "    uint8_t unlock_type;  /* 0 free, 1 clear district N, 2 clear campaign */",
          "    uint8_t unlock_arg;",
          "    CnStats stats;",
          "} CnCharDef;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *name;",
          "    const char *desc;",
          "    const char *tiles;",
          "    const char *music;",
          "    uint8_t id;",
          "    uint8_t boss;",
          "    uint8_t fog;",
          "    uint8_t hazard;      /* hazard tile percent */",
          "    uint8_t shield_mul;  /* percent */",
          "    uint8_t train;",
          "    uint8_t rooms;",
          "    uint8_t wave_min;",
          "    uint8_t wave_max;",
          "    uint8_t pool_off;",
          "    uint8_t pool_len;",
          "    uint8_t elites[3];",
          "    uint16_t accent;",
          "} CnDistrictDef;",
          "",
          "typedef struct {",
          "    uint8_t enemy;",
          "    uint8_t weight;",
          "} CnSpawnWeight;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *name;",
          "    const char *desc;",
          "    int16_t cost;",
          "    int16_t step;",
          "    uint8_t max;",
          "    uint8_t stat;        /* index into CnStats */",
          "} CnUpgradeDef;",
          "",
          "typedef struct {",
          "    const char *label;",
          "    const char *result;",
          "    uint8_t effect;       /* CnEventEffect */",
          "    int16_t value;",
          "} CnEventChoice;",
          "",
          "typedef struct {",
          "    const char *title;",
          "    const char *text;",
          "    uint8_t choice_count;",
          "    CnEventChoice choice[3];",
          "} CnEventDef;",
          "",
          "typedef struct {",
          "    const char *name;",
          "    const char *desc;",
          "    uint8_t stat;         /* CnAchStat */",
          "    int32_t value;",
          "} CnAchDef;",
          "",
          "typedef struct {",
          "    const char *speaker;",
          "    const char *text;",
          "} CnStoryLine;",
          "",
          "typedef struct {",
          "    const char *key;",
          "    const char *title;",
          "    uint8_t cg;           /* CnCgId + 1, 0 = none */",
          "    uint8_t portrait;     /* CnPortraitId + 1, 0 = none */",
          "    uint8_t line_off;",
          "    uint8_t line_count;",
          "} CnStorySeg;",
          "",
          "extern const CnWeaponDef cn_weapons[CN_WEAPON_COUNT];",
          "extern const CnChipDef cn_chips[CN_CHIP_COUNT];",
          "extern const CnEnemyDef cn_enemy_defs[CN_ENEMY_COUNT];",
          "extern const CnBossDef cn_bosses[CN_BOSS_COUNT];",
          "extern const CnCharDef cn_chars[CN_CHAR_COUNT];",
          "extern const CnDistrictDef cn_districts[CN_DISTRICT_COUNT];",
          "extern const CnSpawnWeight cn_spawn_pool[];",
          "extern const CnUpgradeDef cn_upgrades[CN_UPGRADE_COUNT];",
          "extern const CnEventDef cn_events[CN_EVENT_COUNT];",
          "extern const CnAchDef cn_achievements[CN_ACH_COUNT];",
          "extern const CnStorySeg cn_story[CN_STORY_COUNT];",
          "extern const CnStoryLine cn_story_lines[];",
          "extern const char *const cn_stat_names[CN_STAT_COUNT];",
          "/* asset id lookups by content key */",
          "extern const uint16_t cn_char_sprite[CN_CHAR_COUNT];   /* idle0; +1 idle1, +2 atk */",
          "extern const uint16_t cn_enemy_sprite[CN_ENEMY_COUNT]; /* frame 0; +1 frame 1 */",
          "extern const uint16_t cn_boss_sprite[CN_BOSS_COUNT];   /* frame 0; +1 frame 1 */",
          "extern const uint16_t cn_weapon_icon[CN_WEAPON_COUNT];",
          "extern const uint16_t cn_chip_icon[CN_CHIP_COUNT];",
          "extern const uint16_t cn_char_portrait[CN_CHAR_COUNT];",
          "",
          "#endif", ""]

    h.insert(h.index("typedef struct {") - 1, f"#define CN_STAT_COUNT {len(STATS)}")

    c += ["/* Generated by tools/compile_data.py - do not edit. */",
          '#include "data_gen.h"', ""]

    c.append(f"const char *const cn_stat_names[CN_STAT_COUNT] = {{")
    c.append("    " + ", ".join(cstr(s) for s in STATS))
    c.append("};\n")

    c.append(f"const CnWeaponDef cn_weapons[CN_WEAPON_COUNT] = {{")
    for w in weapons:
        c.append("    {" + ", ".join([
            cstr(w["key"]), cstr(w["name"]), cstr(w["desc"]),
            f".hue = CN_HUE_{w['hue'].upper()}",
            f".kind = CN_WK_{w['kind'].upper()}",
            f".tier = {w['tier']}",
            f".dmg = {w['dmg']}", f".cd = {w['cd']}", f".speed = {w['speed']}",
            f".count = {w['count']}", f".spread = {w['spread']}", f".pierce = {w['pierce']}",
            f".range = {w['range']}", f".radius = {w['radius']}",
        ]) + "},")
    c.append("};\n")

    c.append(f"const CnChipDef cn_chips[CN_CHIP_COUNT] = {{")
    for chip in chips:
        c.append("    {" + ", ".join([
            cstr(chip["key"]), cstr(chip["name"]), cstr(chip["desc"]),
            f".cat = CN_CAT_{chip['cat'].upper()}",
            f".rarity = {chip['rarity']}",
            f".price = {chip['price']}",
            f".stats = {stats_init(chip.get('mods', {}), 'chip ' + chip['key'])}",
        ]) + "},")
    c.append("};\n")

    c.append(f"const CnEnemyDef cn_enemy_defs[CN_ENEMY_COUNT] = {{")
    for e in enemies:
        if e["move"] not in ENEMY_MOVES:
            raise SystemExit(f"enemy {e['key']}: unknown move {e['move']}")
        if e["atk"] not in ENEMY_ATKS:
            raise SystemExit(f"enemy {e['key']}: unknown atk {e['atk']}")
        c.append("    {" + ", ".join([
            cstr(e["key"]), cstr(e["name"]), cstr(e["desc"]),
            f".size = {e['size']}", f".tier = {e['tier']}",
            f".elite = {1 if e.get('elite') else 0}",
            f".hp = {e['hp']}", f".speed = {e['speed']}", f".touch = {e['touch']}",
            f".pigment = {e['pigment']}",
            f".move = CN_EM_{e['move'].upper()}", f".atk = CN_EA_{e['atk'].upper()}",
            f".cd = {e['cd']}", f".range = {e['range']}", f".proj = {e['proj']}",
            f".count = {e['count']}", f".spread = {e['spread']}",
            f".shield = {int(round(e['shield'] * 100))}",
        ]) + "},")
    c.append("};\n")

    # Boss patterns: one flat array, per-boss offsets.
    flat: list[str] = []
    boss_rows: list[str] = []
    for b in bosses:
        phases = b["phases"]
        if not 1 <= len(phases) <= 4:
            raise SystemExit(f"boss {b['key']}: need 1..4 phases")
        lens = []
        for phase in phases:
            lens.append(len(phase))
            for p in phase:
                if p["type"] not in BOSS_PATTERNS:
                    raise SystemExit(f"boss {b['key']}: unknown pattern {p['type']}")
                flat.append("    {" + ", ".join([
                    f".type = CN_BP_{p['type'].upper()}",
                    f".count = {p.get('count', 0)}",
                    f".spread = {p.get('spread', 0)}",
                    f".speed = {p.get('speed', 0)}",
                    f".dmg = {p.get('dmg', 0)}",
                    f".enemy = {ident('CN_EN_', p['enemy']) if 'enemy' in p else '0'}",
                ]) + "},")
        boss_rows.append("    {" + ", ".join([
            cstr(b["key"]), cstr(b["name"]), cstr(b["title"]), cstr(b["desc"]),
            f".district = {b['district']}", f".hp = {b['hp']}",
            f".phase_count = {len(phases)}",
            ".phase_len = {" + ", ".join(str(n) for n in lens) + "}",
            f".patterns = cn_boss_patterns + {len(flat) - sum(lens)}",
        ]) + "},")
    c.append("static const CnBossPattern cn_boss_patterns[] = {")
    c += flat
    c.append("};\n")
    c.append(f"const CnBossDef cn_bosses[CN_BOSS_COUNT] = {{")
    c += boss_rows
    c.append("};\n")

    c.append(f"const CnCharDef cn_chars[CN_CHAR_COUNT] = {{")
    for ch in chars:
        if ch["skill"] not in SKILLS:
            raise SystemExit(f"char {ch['key']}: unknown skill {ch['skill']}")
        starters = ch["starters"]
        if len(starters) != 3 or len({weapons[weapon_index[s]]["hue"] for s in starters}) != 3:
            raise SystemExit(f"char {ch['key']}: starters must be 3 weapons of 3 different hues")
        unlock = ch["unlock"]
        if unlock == "free":
            utype, uarg = 0, 0
        elif unlock == "clear":
            utype, uarg = 2, 0
        elif unlock.startswith("district:"):
            utype, uarg = 1, int(unlock.split(":")[1])
        else:
            raise SystemExit(f"char {ch['key']}: bad unlock {unlock}")
        c.append("    {" + ", ".join([
            cstr(ch["key"]), cstr(ch["code"]), cstr(ch["name"]), cstr(ch["bio"]),
            cstr(ch["skill_name"]), cstr(ch["skill_desc"]), cstr(ch["passive"]),
            f".hue = CN_HUE_{ch['hue'].upper()}",
            f".skill = CN_SK_{ch['skill'].upper()}",
            f".hp = {ch['hp']}", f".speed = {ch['speed']}", f".skill_cd = {ch['skill_cd']}",
            ".starters = {" + ", ".join(ident("CN_WPN_", s) for s in starters) + "}",
            f".unlock_type = {utype}", f".unlock_arg = {uarg}",
            f".stats = {stats_init(ch.get('mods', {}), 'char ' + ch['key'])}",
        ]) + "},")
    c.append("};\n")

    pool: list[str] = []
    c.append(f"const CnDistrictDef cn_districts[CN_DISTRICT_COUNT] = {{")
    for d in districts:
        for key, _ in d["pool"]:
            if key not in enemy_index:
                raise SystemExit(f"district {d['key']}: unknown enemy {key}")
        for key in d["elites"]:
            if key not in enemy_index:
                raise SystemExit(f"district {d['key']}: unknown elite {key}")
        if d["boss"] not in boss_index:
            raise SystemExit(f"district {d['key']}: unknown boss {d['boss']}")
        acc = d["accent"]
        accent565 = ((acc[0] >> 3) << 11) | ((acc[1] >> 2) << 5) | (acc[2] >> 3)
        elites = (d["elites"] + [""]) * 2
        c.append("    {" + ", ".join([
            cstr(d["key"]), cstr(d["name"]), cstr(d["desc"]), cstr(d["tiles"]), cstr(d["music"]),
            f".id = {d['id']}", f".boss = {ident('CN_BOSS_', d['boss'])}",
            f".fog = {d['fog']}", f".hazard = {int(round(d['hazard'] * 100))}",
            f".shield_mul = {int(d['shield_mul'] * 100)}", f".train = {d['train']}",
            f".rooms = {d['rooms']}", f".wave_min = {d['waves'][0]}",
            f".wave_max = {d['waves'][1]}",
            f".pool_off = {len(pool)}", f".pool_len = {len(d['pool'])}",
            ".elites = {" + ", ".join(ident("CN_EN_", k) for k in elites[:3]) + "}",
            f".accent = 0x{accent565:04X}",
        ]) + "},")
        for key, weight in d["pool"]:
            pool.append(f"    {{{ident('CN_EN_', key)}, {weight}}},")
    c.append("};\n")
    c.append("const CnSpawnWeight cn_spawn_pool[] = {")
    c += pool
    c.append("};\n")

    c.append(f"const CnUpgradeDef cn_upgrades[CN_UPGRADE_COUNT] = {{")
    for u in upgrades:
        if u["stat"] not in STATS:
            raise SystemExit(f"upgrade {u['key']}: unknown stat {u['stat']}")
        c.append("    {" + ", ".join([
            cstr(u["key"]), cstr(u["name"]), cstr(u["desc"]),
            f".cost = {u['cost']}", f".step = {u['step']}", f".max = {u['max']}",
            f".stat = {STATS.index(u['stat'])}",
        ]) + "},")
    c.append("};\n")

    # --- asset id lookups ---
    c.append(f"const uint16_t cn_char_sprite[CN_CHAR_COUNT] = {{")
    c.append("    " + ", ".join(ident("CN_SPR_PLAYER_", f"{ch['key']}_idle0") for ch in chars))
    c.append("};\n")
    c.append(f"const uint16_t cn_enemy_sprite[CN_ENEMY_COUNT] = {{")
    c.append("    " + ", ".join(ident("CN_SPR_ENEMY_", f"{e['key']}_0") for e in enemies))
    c.append("};\n")
    c.append(f"const uint16_t cn_boss_sprite[CN_BOSS_COUNT] = {{")
    c.append("    " + ", ".join(ident("CN_SPR_BOSS_", f"{b['key']}_0") for b in bosses))
    c.append("};\n")
    c.append(f"const uint16_t cn_weapon_icon[CN_WEAPON_COUNT] = {{")
    c.append("    " + ", ".join(ident("CN_ICO_WEAPON_", w["key"]) for w in weapons))
    c.append("};\n")
    c.append(f"const uint16_t cn_chip_icon[CN_CHIP_COUNT] = {{")
    c.append("    " + ", ".join(ident("CN_ICO_CHIP_", ch["key"]) for ch in chips))
    c.append("};\n")
    c.append(f"const uint16_t cn_char_portrait[CN_CHAR_COUNT] = {{")
    c.append("    " + ", ".join(ident("CN_PORTRAIT_", ch["key"]) for ch in chars))
    c.append("};\n")

    # --- events, achievements, story ---
    # Counts are at least 1 so the tables are valid C even before the content
    # files exist (a zeroed placeholder row is emitted in that case).
    c.append(f"const CnEventDef cn_events[{max(1, len(events))}] = {{")
    for e in events:
        choices = e.get("choices", [])
        if not 1 <= len(choices) <= 3:
            raise SystemExit(f"event {e['title']}: need 1..3 choices")
        rows = []
        for ch in choices:
            if ch["effect"] not in EVENT_EFFECTS:
                raise SystemExit(f"event {e['title']}: unknown effect {ch['effect']}")
            rows.append("{" + ", ".join([
                cstr(ch["label"]), cstr(ch.get("result", "")),
                f".effect = CN_EE_{ch['effect'].upper()}",
                f".value = {int(ch.get('value', 0))}",
            ]) + "}")
        rows += ["{0}"] * (3 - len(rows))
        c.append("    {" + ", ".join([
            cstr(e["title"]), cstr(e["text"]), f".choice_count = {len(choices)}",
            ".choice = {" + ", ".join(rows) + "}",
        ]) + "},")
    if not events:
        c.append("    {0},")
    c.append("};\n")

    c.append(f"const CnAchDef cn_achievements[{max(1, len(achievements))}] = {{")
    for a in achievements:
        if a["stat"] not in ACH_STATS:
            raise SystemExit(f"achievement {a['name']}: unknown stat {a['stat']}")
        c.append("    {" + ", ".join([
            cstr(a["name"]), cstr(a["desc"]),
            f".stat = CN_AS_{a['stat'].upper()}", f".value = {int(a['value'])}",
        ]) + "},")
    if not achievements:
        c.append("    {0},")
    c.append("};\n")

    lines: list[str] = []
    story_rows: list[str] = []
    for seg in story:
        seg_lines = seg.get("lines", [])
        if not 1 <= len(seg_lines) <= 255:
            raise SystemExit(f"story {seg['key']}: need 1..255 lines")
        story_rows.append("    {" + ", ".join([
            cstr(seg["key"]), cstr(seg.get("title", "")),
            f".cg = {int(seg.get('cg', 0))}",
            f".portrait = {int(seg.get('portrait', 0))}",
            f".line_off = {len(lines)}", f".line_count = {len(seg_lines)}",
        ]) + "},")
        for speaker, text in seg_lines:
            lines.append("    {" + ", ".join([cstr(speaker), cstr(text)]) + "},")
    if not story_rows:
        story_rows.append("    {0},")
        lines.append("    {0},")
    c.append(f"const CnStorySeg cn_story[CN_STORY_COUNT] = {{")
    c += story_rows
    c.append("};\n")
    c.append("const CnStoryLine cn_story_lines[] = {")
    c += lines
    c.append("};\n")

    (out_dir / "data_gen.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    (out_dir / "data_gen.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    print(f"data: {len(weapons)} weapons, {len(chips)} chips, {len(enemies)} enemies, "
          f"{len(bosses)} bosses ({len(flat)} patterns), {len(chars)} characters, "
          f"{len(districts)} districts, {len(upgrades)} upgrades -> {out_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
