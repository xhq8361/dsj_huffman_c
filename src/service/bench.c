#include "service_internal.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
static const char *queue_names[] = {"heap", "list", "linked", "circular", "doubly", "circular_doubly", "static"};
static const char *tree_names[] = {"pointer", "array"};
static const char *csv_header = "symbol_count,queue_type,repeat,mean_ms,median_ms,min_ms,max_ms,tree_type";
static const char *legacy_header = "symbol_count,queue_type,repeat,mean_ms,median_ms,min_ms,max_ms";
static int name_index(const char *name, const char *const *names, int count) {
    if (!name) return -1;
    for (int i = 0; i < count; ++i) if (!strcmp(name, names[i])) return i;
    return -1;
}
static int compare_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
int huf_service_bench(const HufBenchOptions *o, HufBenchResult *result,
                      HufProgress progress, void *context) {
    if (!o || !result || o->repeat < 1 || o->repeat > 100000 || o->seed > UINT32_MAX) return HUF_E_ARGUMENT;
    memset(result, 0, sizeof *result);
    const char *qname = o->queue ? o->queue : "all", *tname = o->tree ? o->tree : "all";
    int qs[14], ts[14], combos = 0;
    if (strcmp(qname, "all") && name_index(qname, queue_names, 7) < 0) return HUF_E_QUEUE;
    if (strcmp(tname, "all") && name_index(tname, tree_names, 2) < 0) return HUF_E_TREE;
    for (int q = 0; q < 7; ++q) for (int t = 0; t < 2; ++t)
        if ((!strcmp(qname, "all") || !strcmp(qname, queue_names[q])) &&
            (!strcmp(tname, "all") || !strcmp(tname, tree_names[t]))) {
            qs[combos] = q; ts[combos++] = t;
        }
    double *samples = malloc((size_t)combos * (size_t)o->repeat * sizeof *samples);
    if (!samples) return HUF_E_MEMORY;
    uint32_t seed = (uint32_t)o->seed;
    static const int sizes[] = {8, 16, 32, 64, 128, 256};
    int datasets = o->input ? 1 : 6, rc = HUF_OK, completed = 0, last_percent = -1;
    char reference[256][256], codes[256][256];
    for (int d = 0; d < datasets; ++d) {
        uint32_t freq[256] = {0};
        size_t length = 0;
        if (o->input) {
            rc = service_frequencies(o->input, freq, &length);
            if (rc) break;
        } else {
            for (int i = 0; i < sizes[d]; ++i) freq[i] = 1;
            for (int i = sizes[d]; i < 32768; ++i) {
                seed = seed * UINT32_C(1664525) + UINT32_C(1013904223);
                ++freq[(seed >> 16) % (unsigned int)sizes[d]];
            }
        }
        int symbols = 0;
        for (int i = 0; i < 256; ++i) if (freq[i]) ++symbols;
        CoreTree baseline;
        rc = core_tree_build(freq, "heap", "pointer", &baseline);
        if (rc) break;
        core_tree_codes(&baseline, reference); core_tree_free(&baseline);
        /* Warm up and verify codes before measuring every implementation. */
        for (int c = 0; c < combos; ++c) {
            CoreTree tree;
            rc = core_tree_build(freq, queue_names[qs[c]], tree_names[ts[c]], &tree);
            if (rc) break;
            rc = core_tree_codes(&tree, codes);
            if (!rc && memcmp(codes, reference, sizeof codes)) rc = HUF_E_TREE;
            core_tree_free(&tree);
            if (rc) break;
        }
        if (rc) break;
        for (int r = 0; r < o->repeat && !rc; ++r) {
            /* Rotate which implementation runs first in each round. */
            for (int k = 0; k < combos; ++k) {
                int c = (k + r) % combos;
                CoreTree tree;
                double start = service_now_ms();
                rc = core_tree_build(freq, queue_names[qs[c]], tree_names[ts[c]], &tree);
                double elapsed = service_now_ms() - start;
                if (rc) break;
                samples[(size_t)c * (size_t)o->repeat + (size_t)r] = elapsed;
                core_tree_free(&tree); /* free is outside the timed region */
                ++completed;
            }
            int percent = completed * 100 / (datasets * combos * o->repeat);
            if (!rc && progress && percent != last_percent) {
                last_percent = percent;
                if (progress(percent, context)) rc = HUF_E_CANCELLED;
            }
        }
        if (rc) break;
        for (int c = 0; c < combos; ++c) {
            HufBenchRow *row = &result->rows[result->count++];
            row->symbol_count = symbols; row->repeat = o->repeat;
            strcpy(row->queue, queue_names[qs[c]]); strcpy(row->tree, tree_names[ts[c]]);
            double *s = samples + (size_t)c * (size_t)o->repeat, sum = 0;
            for (int r = 0; r < o->repeat; ++r) sum += s[r];
            qsort(s, (size_t)o->repeat, sizeof *s, compare_double);
            row->mean_ms = sum / o->repeat; row->min_ms = s[0]; row->max_ms = s[o->repeat - 1];
            row->median_ms = (s[(o->repeat - 1) / 2] + s[o->repeat / 2]) / 2;
        }
    }
    free(samples);
    if (rc) result->count = 0;
    return rc;
}
static int valid_row(const HufBenchRow *r) {
    if (!memchr(r->queue, 0, sizeof r->queue) || !memchr(r->tree, 0, sizeof r->tree)) return 0;
    if (r->symbol_count < 0 || r->symbol_count > 256 || r->repeat < 1 || r->repeat > 100000) return 0;
    if (name_index(r->queue, queue_names, 7) < 0 || name_index(r->tree, tree_names, 2) < 0) return 0;
    return isfinite(r->mean_ms) && isfinite(r->median_ms) && isfinite(r->min_ms) && isfinite(r->max_ms) &&
           r->min_ms >= 0 && r->min_ms <= r->median_ms && r->median_ms <= r->max_ms &&
           r->min_ms <= r->mean_ms && r->mean_ms <= r->max_ms;
}
int huf_service_bench_export(const char *path, const HufBenchResult *result) {
    if (!result || result->count < 1 || result->count > 84) return HUF_E_ARGUMENT;
    char buffer[32768];
    size_t used = (size_t)snprintf(buffer, sizeof buffer, "%s\n", csv_header);
    for (int i = 0; i < result->count; ++i) {
        const HufBenchRow *r = &result->rows[i];
        if (!valid_row(r)) return HUF_E_ARGUMENT;
        int n = snprintf(buffer + used, sizeof buffer - used, "%d,%s,%d,%.9f,%.9f,%.9f,%.9f,%s\n",
            r->symbol_count, r->queue, r->repeat, r->mean_ms, r->median_ms, r->min_ms, r->max_ms, r->tree);
        if (n < 0 || (size_t)n >= sizeof buffer - used) return HUF_E_LIMIT;
        used += (size_t)n;
    }
    return service_write(path, (const unsigned char *)buffer, used);
}
int huf_service_bench_import(const char *path, HufBenchResult *result) {
    if (!result) return HUF_E_ARGUMENT;
    memset(result, 0, sizeof *result);
    unsigned char *data = NULL; size_t size = 0;
    int rc = service_read(path, &data, &size, 131072);
    if (rc) return rc;
    if (memchr(data, 0, size)) { free(data); return HUF_E_METADATA; }
    char *text = malloc(size + 1);
    if (!text) { free(data); return HUF_E_MEMORY; }
    memcpy(text, data, size); text[size] = 0; free(data);
    char *line = text;
    if (size >= 3 && !memcmp(line, "\xef\xbb\xbf", 3)) line += 3;
    int header = 1, legacy = 0;
    while (*line) {
        char *end = strchr(line, '\n'), *next = end ? end + 1 : line + strlen(line);
        if (end) *end = 0;
        size_t len = strlen(line);
        if (len && line[len - 1] == '\r') line[--len] = 0;
        if (header) {
            legacy = !strcmp(line, legacy_header);
            if (!legacy && strcmp(line, csv_header)) { rc = HUF_E_METADATA; break; }
            header = 0;
        } else if (len) {
            if (result->count == 84) { rc = HUF_E_LIMIT; break; }
            HufBenchRow *r = &result->rows[result->count];
            int consumed = 0, fields;
            if (legacy) {
                strcpy(r->tree, "pointer");
                fields = sscanf(line, "%d,%19[^,],%d,%lf,%lf,%lf,%lf%n",
                    &r->symbol_count, r->queue, &r->repeat, &r->mean_ms, &r->median_ms,
                    &r->min_ms, &r->max_ms, &consumed);
            } else fields = sscanf(line, "%d,%19[^,],%d,%lf,%lf,%lf,%lf,%7[^\r\n]%n",
                    &r->symbol_count, r->queue, &r->repeat, &r->mean_ms, &r->median_ms,
                    &r->min_ms, &r->max_ms, r->tree, &consumed);
            if (fields != (legacy ? 7 : 8) || !consumed || line[consumed] || !valid_row(r)) {
                rc = HUF_E_METADATA; break;
            }
            for (int i = 0; i < result->count; ++i)
                if (result->rows[i].symbol_count == r->symbol_count &&
                    !strcmp(result->rows[i].queue, r->queue) && !strcmp(result->rows[i].tree, r->tree))
                    rc = HUF_E_METADATA;
            if (rc) break;
            ++result->count;
        }
        line = next;
    }
    free(text);
    if (!rc && !result->count) rc = HUF_E_METADATA;
    if (rc) result->count = 0;
    return rc;
}
int huf_service_analysis_export(const char *path, const HufAnalysis *r) {
    if (!r) return HUF_E_ARGUMENT;
    char *buffer = malloc(131072);
    if (!buffer) return HUF_E_MEMORY;
    size_t used = (size_t)sprintf(buffer, "symbol,frequency,probability,code,length\n");
    for (int i = 0; i < 256; ++i) if (r->frequencies[i]) {
        if (!memchr(r->codes[i], 0, 256) || !r->original_size) { free(buffer); return HUF_E_ARGUMENT; }
        int n = snprintf(buffer + used, 131072 - used, "%d,%lu,%.12f,%s,%zu\n",
            i, r->frequencies[i], (double)r->frequencies[i] / (double)r->original_size,
            r->codes[i], strlen(r->codes[i]));
        if (n < 0 || (size_t)n >= 131072 - used) { free(buffer); return HUF_E_LIMIT; }
        used += (size_t)n;
    }
    int rc = service_write(path, (const unsigned char *)buffer, used);
    free(buffer); return rc;
}
