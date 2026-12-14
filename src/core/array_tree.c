#include "core.h"
#include <stdlib.h>
#include <string.h>

int core_array_build(const uint32_t freq[256], const char *queue, CoreTree *t) {
    t->storage = 1;
    uint64_t total = 0;
    int symbols = 0;
    for (int i = 0; i < 256; ++i) if (freq[i]) { total += freq[i]; ++symbols; }
    if (total > UINT32_MAX) return HUF_E_LIMIT;
    CoreQueue *q = NULL;
    int rc = core_queue_create(queue, &q);
    if (rc) return rc;
    if (symbols) {
        t->a = calloc((size_t)(2 * symbols - 1), sizeof *t->a);
        if (!t->a) { core_queue_free(q); return HUF_E_MEMORY; }
    }
    for (int i = 0; i < 256; ++i) if (freq[i]) {
        int index = t->count++;
        t->a[index] = (HufNode){freq[i], i, -1, -1, -1};
        CoreItem item = {freq[i], (unsigned int)index, index};
        if ((rc = core_queue_push(q, item))) goto done;
    }
    while (core_queue_size(q) > 1) {
        CoreItem left, right;
        core_queue_pop(q, &left); core_queue_pop(q, &right);
        int index = t->count++;
        uint32_t weight = left.freq + right.freq;
        t->a[index] = (HufNode){weight, -1, -1, left.index, right.index};
        t->a[left.index].parent = index; t->a[right.index].parent = index;
        CoreItem item = {weight, (unsigned int)index, index};
        if ((rc = core_queue_push(q, item))) goto done;
    }
    if (core_queue_size(q)) { CoreItem item; core_queue_pop(q, &item); t->root = item.index; }
done:
    core_queue_free(q);
    if (rc) core_tree_free(t);
    return rc;
}
int core_array_codes(const CoreTree *t, char codes[256][256]) {
    for (int i = 0; i < t->count; ++i) if (t->a[i].symbol >= 0) {
        char reverse[256]; int n = 0, current = i;
        while (current != t->root) {
            int parent = t->a[current].parent;
            if (parent <= current || parent >= t->count || n >= 255) return HUF_E_TREE;
            reverse[n++] = t->a[parent].left == current ? '0' : '1';
            current = parent;
        }
        if (!n) reverse[n++] = '0';
        char *code = codes[t->a[i].symbol];
        for (int j = 0; j < n; ++j) code[j] = reverse[n - j - 1];
        code[n] = '\0';
    }
    return HUF_OK;
}
int core_array_decode(const unsigned char *payload, size_t size, int padding,
                      const CoreTree *t, size_t length, unsigned char **data) {
    *data = NULL;
    int rc = core_bits_validate(payload, size, padding);
    if (rc) return rc;
    CoreBits reader = {(unsigned char *)payload, 0, size * 8 - (size_t)padding};
    if (t->root < 0 && (length || reader.limit)) return HUF_E_BITS;
    if (t->root >= 0 && (!length || t->a[t->root].frequency != length)) return HUF_E_FREQUENCY;
    unsigned char *out = malloc(length ? length : 1);
    if (!out) return HUF_E_MEMORY;
    size_t used = 0;
    int current = t->root;
    while (reader.position < reader.limit) {
        unsigned int bit = 0;
        core_bits_read(&reader, &bit);
        if (current < 0 || current >= t->count) goto invalid;
        if (t->a[t->root].symbol >= 0) { if (bit) goto invalid; }
        else current = bit ? t->a[current].right : t->a[current].left;
        if (current < 0 || current >= t->count) goto invalid;
        if (t->a[current].symbol >= 0) {
            if (used == length) goto invalid;
            out[used++] = (unsigned char)t->a[current].symbol; current = t->root;
        }
    }
    if (used != length || current != t->root) goto invalid;
    *data = out; return HUF_OK;
invalid:
    free(out); return HUF_E_BITS;
}
