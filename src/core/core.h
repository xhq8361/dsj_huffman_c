#ifndef HUF_CORE_INTERNAL_H
#define HUF_CORE_INTERNAL_H
#include "huf.h"
#include <stdint.h>
#include <stdio.h>
typedef struct CoreItem { uint32_t freq; unsigned int sequence; int index; } CoreItem;
typedef struct CoreQueue CoreQueue;
int core_queue_create(const char *kind, CoreQueue **queue);
void core_queue_free(CoreQueue *queue);
int core_queue_push(CoreQueue *queue, CoreItem item);
int core_queue_pop(CoreQueue *queue, CoreItem *item);
int core_queue_size(const CoreQueue *queue);
typedef struct CorePointerNode {
    uint32_t freq;
    int symbol, index;
    struct CorePointerNode *parent, *left, *right;
} CorePointerNode;
typedef struct CoreTree {
    int storage, count, root;
    CorePointerNode *p[511];
    HufNode *a;
} CoreTree;
int core_tree_build(const uint32_t freq[256], const char *queue, const char *storage, CoreTree *tree);
void core_tree_free(CoreTree *tree);
int core_tree_codes(const CoreTree *tree, char codes[256][256]);
int core_array_build(const uint32_t freq[256], const char *queue, CoreTree *tree);
int core_array_codes(const CoreTree *tree, char codes[256][256]);
int core_array_decode(const unsigned char *payload, size_t size, int padding,
                      const CoreTree *tree, size_t length, unsigned char **data);
void core_tree_snapshot(const CoreTree *tree, HufNode nodes[511]);
int core_encode(const unsigned char *data, size_t size, char codes[256][256],
                unsigned char **payload, size_t *payload_size, int *padding);
int core_decode(const unsigned char *payload, size_t size, int padding,
                const CoreTree *tree, size_t length, unsigned char **data);
typedef struct CoreBits { unsigned char *data; size_t position, limit; } CoreBits;
int core_bits_write(CoreBits *bits, unsigned int bit);
int core_bits_read(CoreBits *bits, unsigned int *bit);
int core_bits_validate(const unsigned char *data, size_t size, int padding);
uint32_t core_crc32(const unsigned char *data, size_t size);
typedef struct CoreCod {
    uint32_t frequencies[256], length, crc;
    const unsigned char *payload;
    size_t payload_size;
    int padding, symbols;
} CoreCod;
int core_cod_parse(const unsigned char *data, size_t size, CoreCod *cod);
int core_cod_pack(const CoreCod *cod, unsigned char **data, size_t *size);
#endif
