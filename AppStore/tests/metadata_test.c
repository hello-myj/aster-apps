/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Run against a real RISC-V Store AST. All mutations stay in the prefix buffer. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define STORE_URL "https://localhost"
#include "../src/main.c"

static char last_log[256];
void aster_log(uint32_t level, const char *msg, uint32_t len)
{
    (void)level;
    assert(len < sizeof(last_log));
    memcpy(last_log, msg, len);
    last_log[len] = 0;
}
int32_t aster_appmgr_count(void) { return 0; }
int32_t aster_appmgr_list(uint32_t i, aster_app_info_t *info, uint32_t size) { return ASTER_EINVAL; }
int32_t aster_gfx_bmp_free(uint32_t handle) { return ASTER_EINVAL; }

static void load_prefix(const char *file)
{
    FILE *stream = fopen(file, "rb");
    assert(stream);
    body_len = fread(body, 1, 4096, stream);
    fclose(stream);
    assert(body_len == 4096);
    chunk_end = body_len - 1;
}

static void change_abi(const char *key, const char *value)
{
    uint32_t offset = little32(body + 12), length = little32(body + 16);
    assert(offset < body_len && length <= body_len - offset);
    assert(!json_parse(&doc, body + offset, length));
    int index = json_key(&doc, json_key(&doc, 0, "abi"), key);
    assert(index >= 0);
    json_token token = doc.tokens[index];
    assert(token.type == '"' && (size_t)(token.end - token.start) == strlen(value) + 2);
    memcpy(body + offset + token.start + 1, value, strlen(value));
}

static void test_update(const char *file)
{
    strcpy(device.board, "osptek-p4-st7102");
    strcpy(target, "riscv");
    strcpy(local_version, "0.0.0");
    device.abi_version = ASTER_ABI_VERSION;
    device.feature_flags = UINT64_MAX;
    load_prefix(file);
    assert(!read_update_version() && update_available);
    change_abi("min", "4.7");
    assert(read_update_version() < 0);
    load_prefix(file);
    change_abi("target", "4.7.0");
    assert(read_update_version() < 0);
    load_prefix(file);
    change_abi("min", "5.1");
    assert(read_update_version() < 0);
    load_prefix(file);
    device.feature_flags = 0;
    assert(read_update_version() < 0);
    device.feature_flags = UINT64_MAX;
    strcpy(target, "xtensa");
    assert(read_update_version() < 0);
}

static void test_catalog(void)
{
    device.abi_version = ASTER_ABI_VERSION;
    device.feature_flags = 3;
    assert(!matches_device(0x040700, 3));
    assert(!matches_device(0x050100, 3));
    assert(matches_device(0x050000, 3));
    strcpy(body, "{\"catalog_views\":[{\"id\":47,\"abi\":263936,\"features\":0},"
                 "{\"id\":50,\"abi\":327680,\"features\":3}]}");
    assert(!json_parse(&doc, body, strlen(body)));
    assert(select_catalog() == SELECTED_CATALOG && !strcmp(catalog_prefix, "v50-"));

    strcpy(body, "{\"items\":[{\"id\":\"test.permissions\",\"name\":\"Test\",\"version\":\"1.0\","
                 "\"release\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\","
                 "\"bytes\":100,\"file_count\":1,\"permissions\":[\"mic\",\"camera\",\"pcm\","
                 "\"ime\",\"ipc\",\"wifi\",\"cli\",\"appmgr\",\"fs\",\"sd\",\"net\",\"kv\"]}],"
                 "\"total\":1,\"next\":-1}");
    assert(!json_parse(&doc, body, strlen(body)));
    assert(!read_catalog() && entry_count == 1);
    assert(!strcmp(entries[0].permissions,
                   "麦克风, 摄像头, 音频播放, 输入法, 应用间通信, 无线网络设置, 系统命令, "
                   "应用管理, 文件读写, SD 卡访问, 联网, 保存设置"));
}

static void page(const char *views, const char *abi, const char *needs)
{
    int n = snprintf(body, sizeof(body),
                     "{\"board\":\"osptek-p4-st7102\",\"target\":\"riscv\",%s"
                     "\"items\":[{\"id\":\"test.app\",\"name\":\"Test\",\"version\":\"1.0\","
                     "\"target\":\"riscv\",\"boards\":[\"osptek-p4-st7102\"],"
                     "\"screens\":[[480,480]],\"abi_min\":%s,\"requires\":[\"%s\"],"
                     "\"release\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\","
                     "\"bytes\":100,\"file_count\":1,\"permissions\":[]}],\"total\":1,\"next\":-1}",
                     views, abi, needs);
    assert(n > 0 && (size_t)n < sizeof(body) && !json_parse(&doc, body, n));
    last_log[0] = 0;
    wanted = NONE;
    catalog_prefix[0] = 0;
}

static void test_static_abi(void)
{
    const char *foreign = "\"catalog_views\":[{\"id\":47,\"abi\":263936,\"features\":3}],";
    const char *current = "\"catalog_views\":[{\"id\":50,\"abi\":327680,\"features\":3}],";
    const char *needs_camera = "\"catalog_views\":[{\"id\":50,\"abi\":327680,\"features\":16}],";
    strcpy(device.board, "osptek-p4-st7102");
    device.abi_version = ASTER_ABI_VERSION;
    device.feature_flags = 3;
    strcpy(target, "riscv");
    strcpy(static_base, STORE_URL);
    ge.w = ge.h = 480;
    page(foreign, "[4,7,0]", "display");
    assert(!read_catalog() && catalog_ready && !entry_count && !catalog_total && catalog_next == -1);
    assert(strstr(last_log, "STORE empty reason=abi") && strstr(status_line, "当前源暂无兼容应用"));
    icon_tick();
    assert(!wanted && !catalog_prefix[0]);
    page("\"extended_abi\":263936,\"extended_features\":3,", "[4,7,0]", "display");
    assert(!read_catalog() && catalog_ready && !entry_count && !wanted);

    page(current, "[4,7,0]", "display");
    assert(!read_catalog() && wanted == CATALOG && !strcmp(catalog_prefix, "v50-"));
    assert(read_catalog() < 0); /* A selected view must not contain foreign apps. */
    page(foreign, "[5,0,0]", "display");
    assert(!read_catalog() && entry_count == 1); /* Compatible base page still works. */
    page(foreign, "[5,1,0]", "display");
    assert(read_catalog() < 0 && !entry_count);
    page(foreign, "[4,7,0]", "camera");
    assert(read_catalog() < 0);
    page(foreign, "[4,7]", "display");
    assert(read_catalog() < 0);
    page(foreign, "[4,7,0]", "display");
    ge.w = 320;
    assert(read_catalog() < 0);
    ge.w = 480;
    page(foreign, "[4,7,0]", "display");
    *strstr(strstr(body, "\"boards\""), "osptek") = 'x';
    assert(read_catalog() < 0 && !entry_count);
    page(foreign, "[4,7,0]", "display");
    *strstr(strstr(body, "\"total\""), "1") = '2';
    assert(read_catalog() < 0);
    page(foreign, "[4,7,0]", "display");
    char *first = strstr(body, "{\"id\":\"test.app\"");
    char *end = strstr(first, "],\"total\"");
    char second[512];
    int n = snprintf(second, sizeof(second), "%.*s", (int)(end - first), first);
    assert(n > 0 && (size_t)n < sizeof(second));
    memcpy(strstr(second, "4,7,0"), "5,0,0", 5);
    memcpy(strstr(second, "test.app"), "test.new", 8);
    snprintf(end, sizeof(body) - (end - body), ",%s],\"total\":2,\"next\":-1}", second);
    assert(!json_parse(&doc, body, strlen(body)));
    assert(read_catalog() < 0 && !entry_count); /* Mixed major versions. */
    const char *invalid[] = {
        "",
        "\"catalog_views\":[],",
        "\"catalog_views\":[{\"id\":0,\"abi\":263936,\"features\":3}],",
        "\"catalog_views\":[{\"id\":47,\"abi\":263936}],",
        "\"catalog_views\":[{\"id\":47,\"abi\":263936,\"features\":3},"
        "{\"id\":47,\"abi\":263936,\"features\":3}],",
        needs_camera,
        "\"extended_abi\":263936,",
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i) {
        page(invalid[i], "[4,7,0]", "display");
        assert(read_catalog() < 0 && !entry_count && !catalog_ready && !last_log[0]);
    }
    page(needs_camera, "[5,0,0]", "camera");
    assert(read_catalog() < 0);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    test_update(argv[1]);
    test_catalog();
    test_static_abi();
    puts("PASS Store update metadata, catalog views and permission names");
    return 0;
}
