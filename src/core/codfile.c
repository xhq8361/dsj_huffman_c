#include "core.h"
#include <stdlib.h>
#include <string.h>
static uint32_t get32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static void put32(unsigned char *p, uint32_t x) {
    p[0] = (unsigned char)(x >> 24); p[1] = (unsigned char)(x >> 16);
    p[2] = (unsigned char)(x >> 8); p[3] = (unsigned char)x;
}
static int validate(const CoreCod *c) {
    uint64_t sum = 0; int count = 0;
    for (int i = 0; i < 256; ++i) if (c->frequencies[i]) { sum += c->frequencies[i]; ++count; }
    if (count != c->symbols || sum != c->length) return HUF_E_FREQUENCY;
    int rc = core_bits_validate(c->payload, c->payload_size, c->padding);
    if (rc) return rc;
    if (!c->length) return (count || c->payload_size || c->padding || c->crc) ? HUF_E_METADATA : HUF_OK;
    if (!c->payload_size) return HUF_E_BITS;
    uint64_t bits = c->payload_size * UINT64_C(8) - (unsigned int)c->padding;
    unsigned int maxlen = (unsigned int)(count > 1 ? count - 1 : 1);
    if (bits < c->length || bits > (uint64_t)c->length * maxlen) return HUF_E_BITS;
    return HUF_OK;
}
int core_cod_parse(const unsigned char *data, size_t size, CoreCod *c) {
    memset(c, 0, sizeof *c);
    if (size < 4 || memcmp(data, "HUF1", 4)) return HUF_E_MAGIC;
    if (size < 17) return HUF_E_TRUNCATED;
    if (data[4] != 1) return HUF_E_VERSION;
    if (data[5]) return HUF_E_METADATA;
    c->symbols = ((int)data[6] << 8) | data[7];
    if (c->symbols > 256) return HUF_E_METADATA;
    size_t table_end = 12 + (size_t)c->symbols * 5;
    if (size < table_end + 5) return HUF_E_TRUNCATED;
    c->length = get32(data + 8);
    unsigned char seen[256] = {0};
    for (int i = 0; i < c->symbols; ++i) {
        const unsigned char *p = data + 12 + (size_t)i * 5;
        if (seen[p[0]]) return HUF_E_METADATA;
        seen[p[0]] = 1; c->frequencies[p[0]] = get32(p + 1);
        if (!c->frequencies[p[0]]) return HUF_E_FREQUENCY;
    }
    /* Python codfile.py writes its so-called trailer BEFORE the payload. */
    c->crc = get32(data + table_end); c->padding = data[table_end + 4];
    c->payload = data + table_end + 5; c->payload_size = size - table_end - 5;
    return validate(c);
}
int core_cod_pack(const CoreCod *c, unsigned char **data, size_t *size) {
    int rc = validate(c);
    if (rc) return rc;
    size_t metadata = 17 + (size_t)c->symbols * 5;
    if (c->payload_size > SIZE_MAX - metadata) return HUF_E_LIMIT;
    *size = metadata + c->payload_size; *data = calloc(*size, 1);
    if (!*data) return HUF_E_MEMORY;
    unsigned char *p = *data;
    memcpy(p, "HUF1", 4); p[4] = 1;
    p[6] = (unsigned char)(c->symbols >> 8); p[7] = (unsigned char)c->symbols;
    put32(p + 8, c->length); p += 12;
    for (int i = 0; i < 256; ++i) if (c->frequencies[i]) {
        *p++ = (unsigned char)i; put32(p, c->frequencies[i]); p += 4;
    }
    put32(p, c->crc); p[4] = (unsigned char)c->padding;
    if (c->payload_size) memcpy(p + 5, c->payload, c->payload_size);
    return HUF_OK;
}
