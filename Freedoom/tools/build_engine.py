"""Build the pinned DoomGeneric engine as an Aster WASI static library."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import tempfile

from build_zh_font import build_zh_font
from localize_campaign import CAMPAIGN_SOURCES, localize_campaign_source
from localize_menu import localize_menu


PROJECT = Path(__file__).resolve().parents[1]
WORKSPACE = PROJECT.parents[1]
SDK = Path(os.environ.get("ASTER_SDK", WORKSPACE / "aster-sdk")).resolve()
ENGINE_URL = "https://github.com/ozkl/doomgeneric.git"
ENGINE_REV = "e257a09527062bfb986b6e5e0780839b6cbd5b71"
DEFAULT_SOURCE = Path(tempfile.gettempdir()) / "aster-doomgeneric-upstream"
DEFAULT_SYSROOT = PROJECT.parent / "OpenOMF/artifacts/engine-deps/wasi"
OUTPUT = PROJECT / "artifacts/engine"
SAVE_LIMIT = 512 * 1024


def engine_source(checkout: Path, fetch: bool) -> Path:
    if not checkout.exists() and fetch:
        with tempfile.TemporaryDirectory(prefix="doomgeneric-", dir=checkout.parent) as temp:
            staged = Path(temp) / "source"
            subprocess.run(["git", "init", str(staged)], check=True)
            subprocess.run(["git", "-C", str(staged), "fetch", "--depth=1", ENGINE_URL, ENGINE_REV], check=True)
            subprocess.run(["git", "-C", str(staged), "checkout", "--detach", ENGINE_REV], check=True)
            staged.rename(checkout)

    if not (checkout / "doomgeneric/Makefile").is_file():
        raise SystemExit(f"No DoomGeneric source found at {checkout}; use --source")

    revision = subprocess.check_output(["git", "-C", str(checkout), "rev-parse", "HEAD"], text=True).strip()
    if revision != ENGINE_REV:
        raise SystemExit(f"DoomGeneric {ENGINE_REV} is required; found {revision} in {checkout}")
    return checkout / "doomgeneric"


def core_sources(source: Path) -> list[Path]:
    makefile = (source / "Makefile").read_text(encoding="utf-8")
    entries = re.search(r"(?m)^SRC_DOOM\s*=\s*(.+)$", makefile)
    if entries is None:
        raise ValueError("DoomGeneric Makefile has no SRC_DOOM list")
    objects = entries[1].split()
    if not objects or any(not re.fullmatch(r"[A-Za-z0-9_]+\.o", obj) for obj in objects):
        raise ValueError("Unexpected entries in DoomGeneric Makefile")
    return [source / f"{obj[:-2]}.c" for obj in objects if not obj.startswith("doomgeneric_")]


def replace_once(text: str, original: str, replacement: str) -> str:
    if text.count(original) != 1:
        raise ValueError(f"Unexpected DoomGeneric source near {original.splitlines()[0]}")
    return text.replace(original, replacement, 1)


def aster_video_source(source: Path, output: Path) -> Path:
    text = source.read_text(encoding="utf-8")
    start = text.index('else if (strcmp(mode, "rgb565") == 0) {')
    finish = text.index("\n\t}", start)
    profile = text[start:finish]
    original = "s_Fb.blue.offset = 11;\n\t\ts_Fb.green.offset = 5;\n\t\ts_Fb.red.offset = 0;"
    rgb565 = "s_Fb.blue.offset = 0;\n\t\ts_Fb.green.offset = 5;\n\t\ts_Fb.red.offset = 11;"
    if profile.count(original) != 1:
        raise ValueError("Unexpected DoomGeneric RGB565 profile offsets")
    # The 16-bit packer already emits RGB565. Match the reported channel offsets.
    profile = profile.replace(original, rgb565)
    text = text[:start] + profile + text[finish:]
    text = replace_once(text, "void I_FinishUpdate (void)\n{", """static uint16_t aster_rgb565_palette[256];
void DG_DrawIndexedFrame(const uint8_t *indices, const uint16_t *palette);

void I_FinishUpdate (void)
{
    if (s_Fb.bits_per_pixel == 16 && fb_scaling == 1 &&
        s_Fb.xres == SCREENWIDTH && s_Fb.yres == SCREENHEIGHT) {
        DG_DrawIndexedFrame(I_VideoBuffer, aster_rgb565_palette);
        return;
    }
""")
    last_channel = "        colors[i].b = gammatable[usegamma][*palette++];"
    text = replace_once(text, last_channel, last_channel + "\n"
                        "        aster_rgb565_palette[i] = GFX_RGB565(colors[i].r, colors[i].g, colors[i].b);")
    ported = output / source.name
    ported.write_text(text, encoding="utf-8", newline="\n")
    return ported


def split_texture_lookup(text: str) -> str:
    begin = text.index("void R_InitTextures (void)")
    end = text.index("void R_InitFlats (void)", begin)
    block = text[begin:end]
    block = replace_once(block, "void R_InitTextures (void)",
                         "static int aster_texture_index;\n\nvoid AsterInitTextureTables(void)")
    block = replace_once(block, "    for (i=0 ; i<numtextures ; i++)\n\tR_GenerateLookup (i);",
                         """    aster_texture_index = 0;
}

int AsterInitTextureLookupStep(void)
{
    const uint32_t started = DG_GetTicksMs();
    for (int work = 0; aster_texture_index < numtextures; ++work) {
        R_GenerateLookup(aster_texture_index++);
        if (aster_texture_index < numtextures &&
            (work == 31 || DG_GetTicksMs() - started >= 70))
            return 0;
    }
    int i;""")
    block = replace_once(block, "    GenerateTextureHashTable();\n}", """    GenerateTextureHashTable();
    return 1;
}

void R_InitTextures(void)
{
    AsterInitTextureTables();
    while (!AsterInitTextureLookupStep()) {}
}""")
    return text[:begin] + block + text[end:]


def split_sprite_headers(text: str) -> str:
    begin = text.index("void R_InitSpriteLumps (void)")
    end = text.index("void R_InitColormaps (void)", begin)
    block = text[begin:end]
    declarations = "    int\t\ti;\n    patch_t\t*patch;"
    block = replace_once(block, "void R_InitSpriteLumps (void)\n{\n" + declarations,
                         "static int aster_sprite_index = -1;\n\nvoid AsterInitSpriteHeaders(void)\n{")
    block = replace_once(block, "    for (i=0 ; i< numspritelumps ; i++)\n    {", """    aster_sprite_index = 0;
}

int AsterInitSpriteHeadersStep(void)
{
    if (aster_sprite_index < 0)
        AsterInitSpriteHeaders();
    const uint32_t started = DG_GetTicksMs();
    for (int work = 0; aster_sprite_index < numspritelumps; ++work)
    {
        int i = aster_sprite_index++;
        patch_t *patch;""")
    block = replace_once(block, "\tspritetopoffset[i] = SHORT(patch->topoffset)<<FRACBITS;\n    }\n}", """
        spritetopoffset[i] = SHORT(patch->topoffset)<<FRACBITS;
        if (aster_sprite_index < numspritelumps &&
            (work == 31 || DG_GetTicksMs() - started >= 70))
            return 0;
    }
    aster_sprite_index = -1;
    return 1;
}

void R_InitSpriteLumps(void)
{
    AsterInitSpriteHeaders();
    while (!AsterInitSpriteHeadersStep()) {}
}""")
    return text[:begin] + block + text[end:]


def aster_startup_source(name: str, text: str) -> str:
    if name == "r_data.c":
        text = replace_once(text, '#include "r_data.h"', '#include "r_data.h"\n#include "doomgeneric.h"')
        return split_sprite_headers(split_texture_lookup(text))
    if name == "r_main.c":
        text = replace_once(text, 'void R_Init (void)\n{\n    R_InitData ();\n    printf (".");',
                            "void AsterInitRendererTables(void)\n{")
        boundary = "    framecount = 0;\n}"
        return replace_once(text, boundary, boundary + """

void R_Init(void)
{
    R_InitData();
    printf(".");
    AsterInitRendererTables();
}""")
    if name == "doomgeneric.c":
        text = replace_once(text, "void D_DoomMain (void);", "void AsterResetBoot(void);\nint doomgeneric_BootStep(void);")
        text = replace_once(text, "void doomgeneric_Create(int argc, char **argv)",
                            "void doomgeneric_Begin(int argc, char **argv)")
        return replace_once(text, "\tD_DoomMain ();\n}", """    AsterResetBoot();
}

void doomgeneric_Create(int argc, char **argv)
{
    doomgeneric_Begin(argc, argv);
    while (!doomgeneric_BootStep()) {}
}""")

    # The upstream callback cast works on some native platforms. WASM needs
    # the declared result type to match the callback type exactly.
    text = replace_once(text, "I_AtExit((atexit_func_t) G_CheckDemoStatus, true);",
                        "I_AtExit(AsterCheckDemoStatus, true);")
    # Let the ENDOOM callback finish so I_Quit can request an Aster app exit.
    text = replace_once(text, "    I_Endoom(endoom);\n\n\texit(0);", "    I_Endoom(endoom);")
    text = replace_once(text, "void D_DoomMain (void)\n{\n    int p;\n    char file[256];\n    char demolumpname[9];",
                        "static void AsterCheckDemoStatus(void)\n{\n    (void)G_CheckDemoStatus();\n}\n\n"
                        "static char demolumpname[9];\n\nstatic void AsterBootSetup(void)\n{\n    int p;\n    char file[256];")
    text = replace_once(text, '    DEH_printf("R_Init: Init DOOM refresh daemon - ");\n    R_Init ();',
                        "}\n\nstatic void AsterBootLaunch(void)\n{\n    int p;\n    char file[256];")
    return text + """

void AsterInitTextureTables(void);
int AsterInitTextureLookupStep(void);
void R_InitFlats(void);
int AsterInitSpriteHeadersStep(void);
void R_InitColormaps(void);
void AsterInitRendererTables(void);

static int aster_boot_phase;

void AsterResetBoot(void)
{
    aster_boot_phase = 1;
}

int doomgeneric_BootPhase(void)
{
    return aster_boot_phase;
}

int doomgeneric_BootStep(void)
{
    switch (aster_boot_phase) {
    case 0:
        return 1;
    case 1:
        AsterBootSetup();
        break;
    case 2:
        DEH_printf("R_Init: Init DOOM refresh daemon - ");
        AsterInitTextureTables();
        break;
    case 3:
        if (!AsterInitTextureLookupStep())
            return 0;
        printf(".");
        break;
    case 4:
        R_InitFlats();
        printf(".");
        break;
    case 5:
        if (!AsterInitSpriteHeadersStep())
            return 0;
        printf(".");
        break;
    case 6:
        R_InitColormaps();
        printf(".");
        break;
    case 7:
        AsterInitRendererTables();
        break;
    case 8:
        AsterBootLaunch();
        aster_boot_phase = 0;
        return 1;
    }
    ++aster_boot_phase;
    return 0;
}

void D_DoomMain(void)
{
    AsterResetBoot();
    while (!doomgeneric_BootStep()) {}
}
"""


def aster_touch_move_source(text: str) -> str:
    signature = "void G_BuildTiccmd (ticcmd_t* cmd, int maketic)"
    text = replace_once(text, signature, "void freedoom_add_touch_move(int *forward, int *side);\n\n" + signature)
    before_clamp = "\n    if (forward > MAXPLMOVE)"
    return replace_once(text, before_clamp,
                        "\n    freedoom_add_touch_move(&forward, &side);\n" + before_clamp)


def aster_save_source(name: str, text: str) -> str:
    if name == "p_saveg.c":
        begin = text.index("char *P_TempSaveGameFile(void)\n{")
        end = text.index("// Endian-safe integer read/write functions", begin)
        text = text[:begin] + """char *freedoom_save_path(int slot);

char *P_TempSaveGameFile(void)
{
    static char filename[] = "/data/freedoom-save.tmp";
    return filename;
}

char *P_SaveGameFile(int slot)
{
    return freedoom_save_path(slot);
}

""" + text[end:]
        text = replace_once(text, "void P_WriteSaveGameHeader(char *description)\n{",
                            "void P_WriteSaveGameHeader(char *description)\n{\n    savegamelength = 0;")
        return replace_once(text, "    if (fwrite(&value, 1, 1, save_stream) < 1)", """    if (savegame_error)
        return;
    if (savegamelength >= FREEDOOM_SAVE_LIMIT) {
        savegame_error = true;
        return;
    }
    ++savegamelength;
    if (fwrite(&value, 1, 1, save_stream) < 1)""")

    text = replace_once(text, "#define SAVEGAMESIZE\t0x2c000", """int freedoom_commit_save(int slot, const char *temporary_path);
void M_StartMessage(char *string, void *routine, boolean input);""")
    begin = text.index("void G_DoSaveGame (void) \n{")
    end = text.index("//\n// G_InitNew", begin)
    return text[:begin] + r"""void G_DoSaveGame(void)
{
    const char *temporary = P_TempSaveGameFile();
    save_stream = fopen(temporary, "wb");
    boolean saved = false;

    if (save_stream) {
        savegame_error = false;
        P_WriteSaveGameHeader(savedescription);
        P_ArchivePlayers();
        P_ArchiveWorld();
        P_ArchiveThinkers();
        P_ArchiveSpecials();
        P_WriteSaveGameEOF();

        const boolean written = !savegame_error && !ferror(save_stream);
        const int close_result = fclose(save_stream);
        save_stream = NULL;
        if (written && close_result == 0)
            saved = freedoom_commit_save(savegameslot, temporary) == 0;
        remove(temporary);
    }

    gameaction = ga_nothing;
    M_StringCopy(savedescription, "", sizeof(savedescription));
    if (saved) {
        players[consoleplayer].message = DEH_String(GGSAVED);
        R_FillBackScreen();
    } else {
        players[consoleplayer].message = "SAVE FAILED";
        M_StartMessage("SAVE FAILED\nPRESS OK", NULL, false);
    }
}


""" + text[end:]


def aster_touch_menu_source(text: str) -> str:
    text = replace_once(text, "    if (!strcmp(savegamestrings[choice], EMPTYSTRING))\n"
                        "\tsavegamestrings[choice][0] = 0;", """    if (!strcmp(savegamestrings[choice], EMPTYSTRING)) {
        if (gamemode == commercial)
            M_snprintf(savegamestrings[choice], SAVESTRINGSIZE, "MAP%02d SLOT %d", gamemap, choice + 1);
        else
            M_snprintf(savegamestrings[choice], SAVESTRINGSIZE, "E%dM%d SLOT %d", gameepisode, gamemap, choice + 1);
    }""")
    return replace_once(text, "\tif (messageNeedsInput)\n        {", """\tif (messageNeedsInput)
        {
            if (key == KEY_ENTER)
                key = key_menu_confirm;
            else if (key == KEY_ESCAPE)
                key = key_menu_abort;
""")


def aster_quit_source(text: str) -> str:
    text = replace_once(text, '#include "i_system.h"', '#include "i_system.h"\n#include <aster/app.h>')
    return replace_once(text, "#if ORIGCODE\n    SDL_Quit();\n\n    exit(0);\n#endif", "    aster_app_exit(0);")


def build(source: Path, toolchain: Path, sysroot: Path) -> Path:
    ext = ".exe" if os.name == "nt" else ""
    clang = toolchain / "bin" / f"clang{ext}"
    archive_tool = toolchain / "bin" / f"llvm-ar{ext}"
    if not clang.is_file() or not archive_tool.is_file():
        raise SystemExit(f"Set ASTER_WASI_SDK to the SDK toolchain directory; no clang or llvm-ar in {toolchain}")
    if not (sysroot / "include/wasm32-wasi").is_dir():
        raise SystemExit(f"No WASI sysroot at {sysroot}; use --sysroot")

    files = core_sources(source) + [PROJECT / "src/doom_sound.c", PROJECT / "src/doom_music.c",
                                    PROJECT / "src/doom_controls.c", PROJECT / "src/doom_save.c"]
    OUTPUT.mkdir(parents=True, exist_ok=True)
    build_zh_font(OUTPUT / "freedoom_zh_font.inc")
    flags = [str(clang), "--target=wasm32-wasi", f"--sysroot={sysroot}", "-std=gnu11", "-O3",
             "-DNORMALUNIX", "-D_DEFAULT_SOURCE", "-DFEATURE_SOUND", f"-DFREEDOOM_SAVE_LIMIT={SAVE_LIMIT}",
             "-DDOOMGENERIC_RESX=320",
             "-DDOOMGENERIC_RESY=200", "-mbulk-memory", "-ffunction-sections", "-fdata-sections",
             "-I", str(source), "-I", str(PROJECT / "src"),
             "-I", str(SDK / "include"), "-I", str(SDK / "lib/aster")]
    with tempfile.TemporaryDirectory(prefix="compile-", dir=OUTPUT) as temp:
        obj_dir = Path(temp)
        overrides = {"i_video.c": aster_video_source(source / "i_video.c", obj_dir)}
        for name in ("r_data.c", "r_main.c", "doomgeneric.c", "d_main.c"):
            overrides[name] = obj_dir / name
            original = (source / name).read_text(encoding="utf-8")
            overrides[name].write_text(aster_startup_source(name, original), encoding="utf-8", newline="\n")
        overrides["g_game.c"] = obj_dir / "g_game.c"
        game_source = (source / "g_game.c").read_text(encoding="utf-8")
        game_source = aster_save_source("g_game.c", aster_touch_move_source(game_source))
        overrides["g_game.c"].write_text(game_source, encoding="utf-8", newline="\n")
        for name, adapt in (("p_saveg.c", lambda text: aster_save_source("p_saveg.c", text)),
                            ("m_menu.c", lambda text: localize_menu(aster_touch_menu_source(text))),
                            ("i_system.c", aster_quit_source)):
            overrides[name] = obj_dir / name
            original = (source / name).read_text(encoding="utf-8")
            overrides[name].write_text(adapt(original), encoding="utf-8", newline="\n")
        for name in CAMPAIGN_SOURCES:
            overrides[name] = obj_dir / name
            original = (source / name).read_text(encoding="utf-8")
            localized = localize_campaign_source(name, original)
            overrides[name].write_text(localized, encoding="utf-8", newline="\n")
        overrides["i_sound.c"] = obj_dir / "i_sound.c"
        audio_source = (source / "i_sound.c").read_text(encoding="utf-8")
        audio_source = replace_once(audio_source, "#if defined(FEATURE_SOUND) && !defined(__DJGPP__)\n"
                                    "#include <SDL_mixer.h>\n#endif\n", "")
        audio_source = replace_once(audio_source, '#ifdef FEATURE_SOUND\n    M_BindVariable("use_libsamplerate",',
                                    '#if defined(FEATURE_SOUND) && !defined(__wasi__)\n'
                                    '    M_BindVariable("use_libsamplerate",')
        overrides["i_sound.c"].write_text(audio_source, encoding="utf-8", newline="\n")

        def compile_one(path: Path) -> tuple[Path, subprocess.CompletedProcess[str]]:
            obj = obj_dir / path.with_suffix(".o").name
            input_source = overrides.get(path.name, path)
            proc = subprocess.run([*flags, "-c", str(input_source), "-o", str(obj)],
                                  capture_output=True, text=True, encoding="utf-8", errors="replace")
            return obj, proc

        with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
            results = list(pool.map(compile_one, files))
        failures = [(obj, proc) for obj, proc in results if proc.returncode]
        for obj, proc in failures:
            print(f"{obj.name}:\n{proc.stderr}", flush=True)
        if failures:
            raise SystemExit("DoomGeneric compilation failed")

        staged = obj_dir / "libdoomgeneric.a"
        subprocess.run([str(archive_tool), "rcs", str(staged), *(str(obj) for obj, _ in results)], check=True)
        archive = OUTPUT / staged.name
        staged.replace(archive)
    print(f"Compiled {len(files)} objects in {archive} ({archive.stat().st_size} bytes)")
    return archive


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="pinned DoomGeneric git checkout")
    parser.add_argument("--toolchain", type=Path,
                        default=Path(os.environ.get("ASTER_WASI_SDK", SDK / "build/windows-downloads/wasi-sdk-app")))
    parser.add_argument("--sysroot", type=Path, default=DEFAULT_SYSROOT)
    args = parser.parse_args()
    source = engine_source((args.source or DEFAULT_SOURCE).resolve(), fetch=args.source is None)
    print(f"DoomGeneric {ENGINE_REV}\nSource: {source}", flush=True)
    build(source, args.toolchain.resolve(), args.sysroot.resolve())


if __name__ == "__main__":
    main()
