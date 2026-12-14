#include "core.h"
#include <stdlib.h>
#include <string.h>
static int add_pointer(CoreTree *t, uint32_t freq, int symbol, int left, int right) {
    CorePointerNode *n = calloc(1, sizeof *n);
    if (!n) return HUF_E_MEMORY;
    n->freq = freq; n->symbol = symbol; n->index = t->count;
    if (left >= 0) { n->left = t->p[left]; n->left->parent = n; }
    if (right >= 0) { n->right = t->p[right]; n->right->parent = n; }
    t->p[t->count++] = n;
    return HUF_OK;
}
int core_tree_build(const uint32_t freq[256], const char *queue, const char *storage, CoreTree *t) {
    memset(t, 0, sizeof *t); t->root = -1;
    if (storage && !strcmp(storage, "array")) return core_array_build(freq, queue, t);
    if (!storage || strcmp(storage, "pointer")) return HUF_E_TREE;
    uint64_t total = 0;
    for (int i = 0; i < 256; ++i) total += freq[i];
    if (total > UINT32_MAX) return HUF_E_LIMIT;
    CoreQueue *q = NULL;
    int rc = core_queue_create(queue, &q);
    if (rc) return rc;
    for (int i = 0; i < 256; ++i) if (freq[i]) {
        CoreItem item = {freq[i], (unsigned int)t->count, t->count};
        rc = add_pointer(t, freq[i], i, -1, -1);
        if (rc || (rc = core_queue_push(q, item))) goto done;
    }
    while (core_queue_size(q) > 1) {
        CoreItem l, r;
        core_queue_pop(q, &l); core_queue_pop(q, &r);
        CoreItem item = {l.freq + r.freq, (unsigned int)t->count, t->count};
        rc = add_pointer(t, item.freq, -1, l.index, r.index);
        if (rc || (rc = core_queue_push(q, item))) goto done;
    }
    if (core_queue_size(q)) { CoreItem item; core_queue_pop(q, &item); t->root = item.index; }
done:
    core_queue_free(q);
    if (rc) core_tree_free(t);
    return rc;
}
void core_tree_free(CoreTree *t) {
    if (!t->storage) for (int i = 0; i < t->count; ++i) free(t->p[i]);
    free(t->a); memset(t, 0, sizeof *t); t->root = -1;
}
static void pointer_codes(const CorePointerNode *n, char prefix[256], int depth, char codes[256][256]) {
    if (n->symbol >= 0) {
        if (!depth) { prefix[0] = '0'; depth = 1; }
        memcpy(codes[n->symbol], prefix, (size_t)depth); codes[n->symbol][depth] = '\0'; return;
    }
    prefix[depth] = '0'; pointer_codes(n->left, prefix, depth + 1, codes);
    prefix[depth] = '1'; pointer_codes(n->right, prefix, depth + 1, codes);
}
int core_tree_codes(const CoreTree *t, char codes[256][256]) {
    memset(codes, 0, 256 * 256);
    if (t->storage) return core_array_codes(t, codes);
    char prefix[256];
    if (t->root >= 0) pointer_codes(t->p[t->root], prefix, 0, codes);
    return HUF_OK;
}
void core_tree_snapshot(const CoreTree *t, HufNode nodes[511]) {
    if (t->storage) {
        if (t->count) memcpy(nodes, t->a, (size_t)t->count * sizeof *nodes);
        return;
    }
    for (int i = 0; i < t->count; ++i) {
        const CorePointerNode *n = t->p[i];
        nodes[i] = (HufNode){n->freq, n->symbol, n->parent ? n->parent->index : -1,
                            n->left ? n->left->index : -1, n->right ? n->right->index : -1};
    }
}
int core_encode(const unsigned char *data, size_t size, char codes[256][256],
                unsigned char **payload, size_t *payload_size, int *padding) {
    size_t lengths[256], bits = 0;
    for (int i = 0; i < 256; ++i) lengths[i] = strlen(codes[i]);
    for (size_t i = 0; i < size; ++i) {
        size_t n = lengths[data[i]];
        if (!n) return HUF_E_BITS;
        if (bits > SIZE_MAX - n - 7) return HUF_E_LIMIT;
        bits += n;
    }
    *payload_size = (bits + 7) / 8; *padding = (int)((8 - bits % 8) % 8);
    *payload = calloc(*payload_size ? *payload_size : 1, 1);
    if (!*payload) return HUF_E_MEMORY;
    CoreBits writer = {*payload, 0, bits};
    for (size_t i = 0; i < size; ++i)
        for (size_t j = 0; j < lengths[data[i]]; ++j)
            core_bits_write(&writer, (unsigned int)(codes[data[i]][j] - '0'));
    return HUF_OK;
}
int core_decode(const unsigned char *payload, size_t size, int padding,
                const CoreTree *t, size_t length, unsigned char **data) {
    if (t->storage) return core_array_decode(payload, size, padding, t, length, data);
    *data = NULL;
    int rc = core_bits_validate(payload, size, padding);
    if (rc) return rc;
    CoreBits reader = {(unsigned char *)payload, 0, size * 8 - (size_t)padding};
    if (t->root < 0 && (length || reader.limit)) return HUF_E_BITS;
    if (t->root >= 0 && (!length || t->p[t->root]->freq != length)) return HUF_E_FREQUENCY;
    unsigned char *out = malloc(length ? length : 1);
    if (!out) return HUF_E_MEMORY;
    size_t used = 0;
    const CorePointerNode *root = t->root >= 0 ? t->p[t->root] : NULL, *current = root;
    while (reader.position < reader.limit) {
        unsigned int bit = 0;
        core_bits_read(&reader, &bit);
        if (!current) goto invalid;
        if (root->symbol >= 0) { if (bit) goto invalid; }
        else current = bit ? current->right : current->left;
        if (!current) goto invalid;
        if (current->symbol >= 0) {
            if (used == length) goto invalid;
            out[used++] = (unsigned char)current->symbol; current = root;
        }
    }
    if (used != length || current != root) goto invalid;
    *data = out; return HUF_OK;
invalid:
    free(out); return HUF_E_BITS;
}
