#include "util.h"

#include <string.h>

typedef struct {
    char *buf;
    int cap;
    int len;
} CnOut;

static void out_char(CnOut *o, char c)
{
    if (o->len + 1 < o->cap)
        o->buf[o->len] = c;
    o->len++;
}

static void out_str(CnOut *o, const char *s)
{
    if (!s)
        s = "(null)";
    while (*s)
        out_char(o, *s++);
}

static void out_uint(CnOut *o, uint64_t value, unsigned base, bool upper)
{
    char digits[24];
    int n = 0;
    const char *table = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (value == 0)
        digits[n++] = '0';
    while (value) {
        digits[n++] = table[value % base];
        value /= base;
    }
    while (n > 0)
        out_char(o, digits[--n]);
}

static void out_int(CnOut *o, int64_t value)
{
    if (value < 0) {
        out_char(o, '-');
        out_uint(o, (uint64_t)(-(value + 1)) + 1u, 10, false);
    } else {
        out_uint(o, (uint64_t)value, 10, false);
    }
}

int cn_format(char *buf, int cap, const char *fmt, ...)
{
    CnOut o = { buf, cap, 0 };
    va_list ap;
    va_start(ap, fmt);
    for (const char *p = fmt; *p; ++p) {
        if (*p != '%') {
            out_char(&o, *p);
            continue;
        }
        ++p;
        int longness = 0;
        while (*p == 'l') {
            ++longness;
            ++p;
        }
        switch (*p) {
        case 'd':
        case 'i':
            if (longness >= 2)
                out_int(&o, (int64_t)va_arg(ap, long long));
            else if (longness == 1)
                out_int(&o, (int64_t)va_arg(ap, long));
            else
                out_int(&o, (int64_t)va_arg(ap, int));
            break;
        case 'u':
            if (longness >= 2)
                out_uint(&o, (uint64_t)va_arg(ap, unsigned long long), 10, false);
            else if (longness == 1)
                out_uint(&o, (uint64_t)va_arg(ap, unsigned long), 10, false);
            else
                out_uint(&o, (uint64_t)va_arg(ap, unsigned), 10, false);
            break;
        case 'x':
        case 'X':
            if (longness >= 2)
                out_uint(&o, (uint64_t)va_arg(ap, unsigned long long), 16, *p == 'X');
            else if (longness == 1)
                out_uint(&o, (uint64_t)va_arg(ap, unsigned long), 16, *p == 'X');
            else
                out_uint(&o, (uint64_t)va_arg(ap, unsigned), 16, *p == 'X');
            break;
        case 'c':
            out_char(&o, (char)va_arg(ap, int));
            break;
        case 's':
            out_str(&o, va_arg(ap, const char *));
            break;
        case '%':
            out_char(&o, '%');
            break;
        case 0:
            --p;
            break;
        default:
            out_char(&o, '%');
            out_char(&o, *p);
            break;
        }
    }
    va_end(ap);
    if (cap > 0) {
        int end = o.len < cap - 1 ? o.len : cap - 1;
        buf[end] = 0;
        return end;
    }
    return 0;
}

uint32_t cn_crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void cn_rng_seed(CnRng *rng, uint32_t seed)
{
    rng->state = seed ? seed : 0x9E3779B9u;
}

uint32_t cn_rng_next(CnRng *rng)
{
    uint32_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

int cn_rng_range(CnRng *rng, int lo, int hi)
{
    if (hi <= lo)
        return lo;
    uint32_t span = (uint32_t)(hi - lo) + 1u;
    return lo + (int)(cn_rng_next(rng) % span);
}
