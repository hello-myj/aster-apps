/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Run against a real RISC-V Store AST. All mutations stay in the prefix buffer. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define STORE_URL "https://localhost"
#include "../src/main.c"

void aster_log(uint32_t level, const char *msg, uint32_t len) {}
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
    assert(select_catalog() == 1 && !strcmp(catalog_prefix, "v50-"));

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

int main(int argc, char **argv)
{
    assert(argc == 2);
    test_update(argv[1]);
    test_catalog();
    puts("PASS Store update metadata, catalog views and permission names");
    return 0;
}
