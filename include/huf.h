#ifndef HUF_H
#define HUF_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Public service ABI, C89 syntax. Paths/messages are UTF-8.
 * Caller owns results; no allocation crosses this interface.
 * Thread-safe. Existing output files are never overwritten. */
enum HufError {
    HUF_OK = 0, HUF_E_ARGUMENT = -1, HUF_E_MEMORY = -2,
    HUF_E_READ = -3, HUF_E_WRITE = -4, HUF_E_EXISTS = -5,
    HUF_E_LIMIT = -6, HUF_E_MAGIC = -7, HUF_E_VERSION = -8,
    HUF_E_TRUNCATED = -9, HUF_E_METADATA = -10, HUF_E_FREQUENCY = -11,
    HUF_E_PADDING = -12, HUF_E_BITS = -13, HUF_E_CRC = -14,
    HUF_E_QUEUE = -15, HUF_E_TREE = -16, HUF_E_CANCELLED = -17
};
typedef struct HufOptions { const char *queue; const char *tree; } HufOptions;
typedef struct HufResult {
    size_t original_size, compressed_size, payload_size, encoded_bits;
    unsigned long crc32;
    int padding, symbol_count;
    double elapsed_ms, tree_ms;
} HufResult;
typedef struct HufNode {
    unsigned long frequency;
    int symbol; /* -1 for an internal node */
    int parent, left, right; /* -1 for no node */
} HufNode;
typedef struct HufAnalysis {
    unsigned long frequencies[256];
    char codes[256][256]; /* absent symbol: empty; single symbol: "0" */
    HufNode nodes[511];
    int node_count, root, symbol_count;
    size_t original_size, encoded_bits, weighted_path_length;
    double entropy, average_length, efficiency, tree_ms;
} HufAnalysis;
const char *huf_strerror(int error);
int huf_service_encode(const char *input, const char *output,
                       const HufOptions *options, HufResult *result);
int huf_service_decode(const char *input, const char *output,
                       const HufOptions *options, HufResult *result);
int huf_service_analyze(const char *input, const HufOptions *options, HufAnalysis *result);
typedef int (*HufProgress)(int percent, void *context); /* nonzero cancels */
typedef struct HufBenchOptions {
    const char *input; /* NULL: six synthetic datasets */
    const char *queue; /* "all" or a queue name */
    const char *tree; /* "all", "pointer" or "array" */
    int repeat; /* 1..100000 */
    unsigned long seed;
} HufBenchOptions;
typedef struct HufBenchRow {
    int symbol_count, repeat;
    char queue[20], tree[8];
    double mean_ms, median_ms, min_ms, max_ms;
} HufBenchRow;
typedef struct HufBenchResult {
    HufBenchRow rows[84];
    int count;
} HufBenchResult;
int huf_service_bench(const HufBenchOptions *options, HufBenchResult *result,
                      HufProgress progress, void *context);
int huf_service_bench_export(const char *path, const HufBenchResult *result);
int huf_service_bench_import(const char *path, HufBenchResult *result);
int huf_service_analysis_export(const char *path, const HufAnalysis *result);
#ifdef __cplusplus
}
#endif
#endif
