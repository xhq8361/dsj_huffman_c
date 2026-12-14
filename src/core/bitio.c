#include "core.h"
int core_bits_validate(const unsigned char *data, size_t size, int padding) {
    if (padding < 0 || padding > 7 || (!size && padding)) return HUF_E_PADDING;
    if (size && !data) return HUF_E_ARGUMENT;
    if (size > SIZE_MAX / 8) return HUF_E_LIMIT;
    if (padding && (data[size - 1] & ((1u << padding) - 1u))) return HUF_E_PADDING;
    return HUF_OK;
}
int core_bits_write(CoreBits *bits, unsigned int bit) {
    if (bit > 1 || bits->position >= bits->limit) return HUF_E_BITS;
    bits->data[bits->position / 8] |= (unsigned char)(bit << (7 - bits->position % 8));
    ++bits->position; return HUF_OK;
}
int core_bits_read(CoreBits *bits, unsigned int *bit) {
    if (bits->position >= bits->limit) return HUF_E_BITS;
    *bit = (bits->data[bits->position / 8] >> (7 - bits->position % 8)) & 1u;
    ++bits->position; return HUF_OK;
}
uint32_t core_crc32(const unsigned char *data, size_t size) {
    /* Local table: no shared mutable state between workers. */
    uint32_t table[256];
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int j = 0; j < 8; ++j) c = (c >> 1) ^ ((c & 1u) ? UINT32_C(0xedb88320) : 0);
        table[i] = c;
    }
    uint32_t c = UINT32_MAX;
    for (size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 255u] ^ (c >> 8);
    return c ^ UINT32_MAX;
}
