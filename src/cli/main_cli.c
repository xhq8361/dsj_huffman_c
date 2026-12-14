#include "huf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#ifdef _WIN32
#include <windows.h>
#endif
static void usage(void) {
    puts("huf_cli encode INPUT OUTPUT [--queue heap] [--tree pointer]");
    puts("huf_cli decode INPUT OUTPUT [--queue heap] [--tree pointer]");
    puts("huf_cli bench [--input FILE] [--queue all] [--tree all] [--repeat 100] [--seed 42] [--csv FILE]");
    puts("queue: heap|list|linked|circular|doubly|circular_doubly|static");
    puts("tree: pointer|array");
}
static int bench_command(int argc, char **argv) {
    HufBenchOptions o = {NULL, "all", "all", 100, 42};
    const char *csv = NULL;
    for (int i = 2; i < argc; i += 2) {
        if (i + 1 == argc) { usage(); return 2; }
        const char *key = argv[i], *value = argv[i + 1];
        if (!strcmp(key, "--input")) o.input = value;
        else if (!strcmp(key, "--csv")) csv = value;
        else if (!strcmp(key, "--queue")) o.queue = value;
        else if (!strcmp(key, "--tree")) o.tree = value;
        else if (!strcmp(key, "--repeat") || !strcmp(key, "--seed")) {
            char *end; errno = 0;
            unsigned long n = strtoul(value, &end, 10);
            if (!*value || *value == '-' || *end || errno ||
                (!strcmp(key, "--repeat") && (!n || n > 100000))) {
                fprintf(stderr, "Invalid numeric option: %s\n", key); return 2;
            }
            if (!strcmp(key, "--repeat")) o.repeat = (int)n; else o.seed = n;
        } else { usage(); return 2; }
    }
    HufBenchResult result;
    int rc = huf_service_bench(&o, &result, NULL, NULL);
    if (!rc && csv) rc = huf_service_bench_export(csv, &result);
    if (rc) { fprintf(stderr, "error %d: %s\n", rc, huf_strerror(rc)); return 1; }
    puts("symbols queue tree repeat mean_ms median_ms min_ms max_ms");
    for (int i = 0; i < result.count; ++i) {
        HufBenchRow *r = &result.rows[i];
        printf("%d %s %s %d %.6f %.6f %.6f %.6f\n", r->symbol_count, r->queue,
               r->tree, r->repeat, r->mean_ms, r->median_ms, r->min_ms, r->max_ms);
    }
    return 0;
}
static int run(int argc, char **argv) {
    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) { usage(); return 0; }
    if (argc >= 2 && !strcmp(argv[1], "bench")) return bench_command(argc, argv);
    if (argc < 4 || (strcmp(argv[1], "encode") && strcmp(argv[1], "decode"))) { usage(); return 2; }
    HufOptions options = {"heap", "pointer"};
    for (int i = 4; i < argc; i += 2) {
        if (i + 1 == argc) { usage(); return 2; }
        if (!strcmp(argv[i], "--queue") || !strcmp(argv[i], "-q")) options.queue = argv[i + 1];
        else if (!strcmp(argv[i], "--tree") || !strcmp(argv[i], "-t")) options.tree = argv[i + 1];
        else { usage(); return 2; }
    }
    HufResult result;
    int rc = !strcmp(argv[1], "encode") ?
        huf_service_encode(argv[2], argv[3], &options, &result) :
        huf_service_decode(argv[2], argv[3], &options, &result);
    if (rc) { fprintf(stderr, "error %d: %s\n", rc, huf_strerror(rc)); return 1; }
    printf("OK %s queue=%s tree=%s original=%zu cod=%zu payload=%zu padding=%d crc=%08lX elapsed_ms=%.3f\n",
        argv[1], options.queue, options.tree, result.original_size, result.compressed_size,
        result.payload_size, result.padding, result.crc32, result.elapsed_ms);
    return 0;
}
#ifdef _WIN32
int wmain(int argc, wchar_t **wargv) {
    SetConsoleOutputCP(CP_UTF8);
    char **argv = calloc((size_t)argc, sizeof *argv);
    if (!argv) return 1;
    int rc = 1;
    for (int i = 0; i < argc; ++i) {
        int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, NULL, 0, NULL, NULL);
        argv[i] = malloc((size_t)n);
        if (!argv[i]) goto done;
        WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, argv[i], n, NULL, NULL);
    }
    rc = run(argc, argv);
done:
    for (int i = 0; i < argc; ++i) free(argv[i]);
    free(argv); return rc;
}
#else
int main(int argc, char **argv) { return run(argc, argv); }
#endif
