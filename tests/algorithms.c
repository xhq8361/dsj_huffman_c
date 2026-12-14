#include "core.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
static const char *queues[] = {"heap", "list", "linked", "circular", "doubly", "circular_doubly", "static"};
static const char *trees[] = {"pointer", "array"};
static uint32_t rng_state = 42;
static uint32_t random32(void) { rng_state = rng_state * 1664525u + 1013904223u; return rng_state; }
static int before(CoreItem a, CoreItem b) { return a.freq < b.freq || (a.freq == b.freq && a.sequence < b.sequence); }
static int test_queues(void) {
    for (int k = 0; k < 7; ++k) {
        CoreQueue *q; CHECK(core_queue_create(queues[k], &q) == 0);
        CoreItem reference[256]; int count = 0;
        for (unsigned int step = 0; step < 20000; ++step) {
            if (!count || (count < 256 && random32() % 3)) {
                CoreItem item = {random32() % 19 + 1, step, (int)step};
                CHECK(core_queue_push(q, item) == 0); reference[count++] = item;
            } else {
                if (count == 256) CHECK(core_queue_push(q, reference[0]) == HUF_E_LIMIT);
                int smallest = 0;
                for (int i = 1; i < count; ++i) if (before(reference[i], reference[smallest])) smallest = i;
                CoreItem actual; CHECK(core_queue_pop(q, &actual) == 0);
                CHECK(actual.freq == reference[smallest].freq && actual.sequence == reference[smallest].sequence && actual.index == reference[smallest].index);
                reference[smallest] = reference[--count];
            }
            CHECK(core_queue_size(q) == count);
        }
        core_queue_free(q); /* also exercises freeing a partially populated ring */
        CHECK(core_queue_create(queues[k], &q) == 0);
        CoreItem unused;
        CHECK(core_queue_pop(q, &unused) == HUF_E_ARGUMENT); core_queue_free(q);
    }
    return 0;
}
static int test_matrix(void) {
    char expected[256][256], actual[256][256];
    HufNode baseline[511], snapshot[511];
    for (int dataset = 0; dataset < 60; ++dataset) {
        uint32_t freq[256] = {0};
        if (dataset == 1) freq[255] = 100;
        else if (dataset == 2) { freq[0] = freq[255] = 100; }
        else if (dataset == 3) for (int i = 0; i < 256; ++i) freq[i] = 1;
        else if (dataset == 4) {
            freq[0] = freq[1] = 1;
            for (int i = 2; i < 40; ++i) freq[i] = freq[i - 1] + freq[i - 2];
        } else if (dataset > 4) for (int i = 0; i < 256; ++i) freq[i] = random32() % (unsigned int)(dataset + 1);
        CoreTree reference;
        CHECK(core_tree_build(freq, "heap", "pointer", &reference) == 0);
        CHECK(core_tree_codes(&reference, expected) == 0); core_tree_snapshot(&reference, baseline);
        int nodes = reference.count, root = reference.root;
        core_tree_free(&reference);
        for (int q = 0; q < 7; ++q) for (int t = 0; t < 2; ++t) {
            CoreTree tree;
            CHECK(core_tree_build(freq, queues[q], trees[t], &tree) == 0);
            CHECK(core_tree_codes(&tree, actual) == 0);
            CHECK(memcmp(expected, actual, sizeof actual) == 0);
            CHECK(tree.count == nodes && tree.root == root);
            core_tree_snapshot(&tree, snapshot);
            for (int i = 0; i < nodes; ++i) {
                CHECK(snapshot[i].frequency == baseline[i].frequency && snapshot[i].symbol == baseline[i].symbol);
                CHECK(snapshot[i].left == baseline[i].left && snapshot[i].right == baseline[i].right && snapshot[i].parent == baseline[i].parent);
            }
            core_tree_free(&tree);
        }
    }
    /* A leaf must precede an internal node of equal weight. */
    uint32_t freq[256] = {0}; freq['A'] = freq['B'] = 1; freq['C'] = 2;
    CoreTree tree;
    CHECK(core_tree_build(freq, "heap", "pointer", &tree) == 0);
    core_tree_codes(&tree, actual);
    CHECK(!strcmp(actual['C'], "0") && !strcmp(actual['A'], "10") && !strcmp(actual['B'], "11"));
    core_tree_free(&tree);
    freq[0] = UINT32_MAX; freq[1] = 1;
    for (int t = 0; t < 2; ++t) CHECK(core_tree_build(freq, "heap", trees[t], &tree) == HUF_E_LIMIT);
    CHECK(core_crc32((const unsigned char *)"123456789", 9) == UINT32_C(0xcbf43926));
    CHECK(core_crc32(NULL, 0) == 0);
    return 0;
}
static int write_text(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (!f) return 1;
    size_t n = strlen(text);
    int rc = fwrite(text, 1, n, f) == n ? 0 : 1;
    if (fclose(f)) rc = 1;
    return rc;
}
static int test_analysis(void) {
    HufAnalysis *a = malloc(sizeof *a); CHECK(a);
    remove("analysis.csv"); remove("sample.CoD");
    CHECK(write_text("sample.bin", "AAAAAAA") == 0);
    HufOptions o = {"circular", "array"};
    CHECK(huf_service_analyze("sample.bin", &o, a) == 0);
    CHECK(a->symbol_count == 1 && a->entropy == 0 && a->average_length == 1 && a->weighted_path_length == 0 && a->encoded_bits == 7);
    CHECK(write_text("sample.bin", "ABBAABBA") == 0);
    CHECK(huf_service_analyze("sample.bin", &o, a) == 0);
    CHECK(a->symbol_count == 2 && a->entropy == 1 && a->average_length == 1 && a->weighted_path_length == 8 && a->efficiency == 100);
    CHECK(huf_service_analysis_export("analysis.csv", a) == 0);
    CHECK(huf_service_analysis_export("analysis.csv", a) == HUF_E_EXISTS);
    CHECK(huf_service_encode("sample.bin", "sample.CoD", &o, NULL) == 0);
    CHECK(huf_service_analyze("sample.CoD", &o, a) == 0);
    CHECK(a->original_size == 8 && a->frequencies['A'] == 4 && a->frequencies['B'] == 4);
    CHECK(huf_service_analyze(NULL, &o, a) == HUF_E_ARGUMENT);
    CHECK(huf_service_analyze("sample.bin", &o, NULL) == HUF_E_ARGUMENT);
    free(a); return 0;
}
typedef struct ProgressState { int last, calls, cancel; } ProgressState;
static int on_progress(int percent, void *opaque) {
    ProgressState *s = opaque;
    if (percent < s->last || percent < 0 || percent > 100) s->last = -999;
    else s->last = percent;
    ++s->calls; return s->cancel;
}
static int test_bench(void) {
    HufBenchOptions o = {NULL, "all", "all", 3, 42};
    HufBenchResult result, restored;
    ProgressState state = {-1, 0, 0};
    CHECK(huf_service_bench(&o, &result, on_progress, &state) == 0);
    CHECK(result.count == 84 && state.last == 100 && state.calls > 1);
    for (int i = 0; i < result.count; ++i) {
        HufBenchRow *r = &result.rows[i];
        CHECK(r->min_ms >= 0 && r->min_ms <= r->median_ms && r->median_ms <= r->max_ms);
        CHECK(r->min_ms <= r->mean_ms && r->mean_ms <= r->max_ms);
    }
    remove("bench.csv");
    CHECK(huf_service_bench_export("bench.csv", &result) == 0);
    CHECK(huf_service_bench_export("bench.csv", &result) == HUF_E_EXISTS);
    CHECK(huf_service_bench_import("bench.csv", &restored) == 0 && restored.count == result.count);
    for (int i = 0; i < result.count; ++i) {
        CHECK(!strcmp(result.rows[i].queue, restored.rows[i].queue) && !strcmp(result.rows[i].tree, restored.rows[i].tree));
        CHECK(fabs(result.rows[i].mean_ms - restored.rows[i].mean_ms) < 1e-8);
    }
    state = (ProgressState){-1, 0, 1};
    CHECK(huf_service_bench(&o, &result, on_progress, &state) == HUF_E_CANCELLED && result.count == 0);
    o.repeat = 0; CHECK(huf_service_bench(&o, &result, NULL, NULL) == HUF_E_ARGUMENT);
    const char *header = "symbol_count,queue_type,repeat,mean_ms,median_ms,min_ms,max_ms,tree_type\n";
    char invalid[512]; snprintf(invalid, sizeof invalid, "%s8,heap,10,nan,1,1,1,pointer\n", header);
    CHECK(write_text("invalid.csv", invalid) == 0);
    CHECK(huf_service_bench_import("invalid.csv", &restored) == HUF_E_METADATA);
    snprintf(invalid, sizeof invalid, "%s8,heap,10,1,1,1,1,pointer\n8,heap,10,1,1,1,1,pointer\n", header);
    CHECK(write_text("invalid.csv", invalid) == 0);
    CHECK(huf_service_bench_import("invalid.csv", &restored) == HUF_E_METADATA);
    return 0;
}
int main(int argc, char **argv) {
    CHECK(argc == 2);
    int rc;
    if (!strcmp(argv[1], "queues")) rc = test_queues();
    else if (!strcmp(argv[1], "matrix")) rc = test_matrix();
    else if (!strcmp(argv[1], "analysis")) rc = test_analysis();
    else if (!strcmp(argv[1], "bench")) rc = test_bench();
    else return 2;
    if (!rc) printf("PASS %s\n", argv[1]);
    return rc;
}
