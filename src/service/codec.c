#include "service_internal.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
static wchar_t *wide_path(const char *path) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (!n) return NULL;
    wchar_t *w = malloc((size_t)n * sizeof *w);
    if (w) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, w, n);
    return w;
}
#endif
double service_now_ms(void) {
#ifdef _WIN32
    LARGE_INTEGER counter, frequency;
    QueryPerformanceCounter(&counter); QueryPerformanceFrequency(&frequency);
    return (double)counter.QuadPart * 1000.0 / (double)frequency.QuadPart;
#else
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
#endif
}
const char *huf_strerror(int error) {
    switch (error) {
    case HUF_OK: return "成功";
    case HUF_E_ARGUMENT: return "参数无效";
    case HUF_E_MEMORY: return "内存不足";
    case HUF_E_READ: return "读取文件失败";
    case HUF_E_WRITE: return "写入文件失败";
    case HUF_E_EXISTS: return "输出文件已存在或与输入冲突";
    case HUF_E_LIMIT: return "数据大小超出 HUF1 或平台限制";
    case HUF_E_MAGIC: return "不是 HUF1 压缩文件";
    case HUF_E_VERSION: return "不支持的文件版本";
    case HUF_E_TRUNCATED: return "文件头、频率表或校验字段截断";
    case HUF_E_METADATA: return "文件元数据无效";
    case HUF_E_FREQUENCY: return "频率表与原始长度或还原内容不一致";
    case HUF_E_PADDING: return "补齐位数无效或补齐位不为零";
    case HUF_E_BITS: return "编码位流无效或不完整";
    case HUF_E_CRC: return "CRC32 校验失败";
    case HUF_E_QUEUE: return "未知的优先队列类型";
    case HUF_E_TREE: return "未知的哈夫曼树存储类型";
    case HUF_E_CANCELLED: return "操作已取消";
    default: return "未知错误";
    }
}
int service_read(const char *path, unsigned char **data, size_t *size, uint64_t limit) {
    *data = NULL; *size = 0;
    if (!path || !*path) return HUF_E_ARGUMENT;
#ifdef _WIN32
    wchar_t *w = wide_path(path);
    if (!w) return HUF_E_ARGUMENT;
    FILE *f = _wfopen(w, L"rb"); free(w);
#else
    FILE *f = fopen(path, "rb");
#endif
    if (!f) return HUF_E_READ;
#ifdef _WIN32
    int seekrc = _fseeki64(f, 0, SEEK_END);
    int64_t end = _ftelli64(f);
    int resetrc = _fseeki64(f, 0, SEEK_SET);
#else
    int seekrc = fseek(f, 0, SEEK_END);
    int64_t end = ftell(f);
    int resetrc = fseek(f, 0, SEEK_SET);
#endif
    if (seekrc || resetrc || end < 0) { fclose(f); return HUF_E_READ; }
    if ((uint64_t)end > limit || (uint64_t)end > SIZE_MAX) { fclose(f); return HUF_E_LIMIT; }
    size_t n = (size_t)end;
    unsigned char *buf = malloc(n ? n : 1);
    if (!buf) { fclose(f); return HUF_E_MEMORY; }
    int rc = HUF_OK;
    if (fread(buf, 1, n, f) != n || fgetc(f) != EOF || ferror(f)) rc = HUF_E_READ;
    if (fclose(f)) rc = HUF_E_READ;
    if (rc) { free(buf); return rc; }
    *data = buf; *size = n; return HUF_OK;
}
int service_output_available(const char *path) {
    if (!path || !*path) return HUF_E_ARGUMENT;
#ifdef _WIN32
    wchar_t *w = wide_path(path);
    if (!w) return HUF_E_ARGUMENT;
    DWORD attr = GetFileAttributesW(w); DWORD e = GetLastError(); free(w);
    if (attr != INVALID_FILE_ATTRIBUTES) return HUF_E_EXISTS;
    if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return HUF_E_WRITE;
#else
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); return HUF_E_EXISTS; }
#endif
    return HUF_OK;
}
int service_write(const char *path, const unsigned char *data, size_t size) {
    if (!path || !*path) return HUF_E_ARGUMENT;
#ifdef _WIN32
    wchar_t *w = wide_path(path);
    if (!w) return HUF_E_ARGUMENT;
    int fd = _wopen(w, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (fd == -1) { free(w); return errno == EEXIST ? HUF_E_EXISTS : HUF_E_WRITE; }
    FILE *f = _fdopen(fd, "wb");
    if (!f) { _close(fd); _wremove(w); free(w); return HUF_E_WRITE; }
#else
    FILE *f = fopen(path, "wbx");
    if (!f) return errno == EEXIST ? HUF_E_EXISTS : HUF_E_WRITE;
#endif
    int rc = fwrite(data, 1, size, f) == size ? HUF_OK : HUF_E_WRITE;
    if (fclose(f)) rc = HUF_E_WRITE;
#ifdef _WIN32
    if (rc) _wremove(w);
    free(w);
#else
    if (rc) remove(path);
#endif
    return rc;
}
static void count_data(const unsigned char *data, size_t n, uint32_t freq[256]) {
    memset(freq, 0, 256 * sizeof *freq);
    for (size_t i = 0; i < n; ++i) ++freq[data[i]];
}
int service_frequencies(const char *path, uint32_t freq[256], size_t *length) {
    unsigned char *data = NULL;
    size_t size = 0;
    int rc = service_read(path, &data, &size, SIZE_MAX);
    if (rc) return rc;
    const char *ext = strrchr(path, '.');
    if (ext && strlen(ext) == 4 && (ext[1] == 'c' || ext[1] == 'C') && (ext[2] == 'o' || ext[2] == 'O') && (ext[3] == 'd' || ext[3] == 'D')) {
        CoreCod cod;
        rc = core_cod_parse(data, size, &cod);
        if (!rc) { memcpy(freq, cod.frequencies, sizeof cod.frequencies); *length = cod.length; }
    } else if (size > UINT32_MAX) rc = HUF_E_LIMIT;
    else { count_data(data, size, freq); *length = size; }
    free(data); return rc;
}
static const char *queue_name(const HufOptions *o) { return o && o->queue ? o->queue : "heap"; }
static const char *tree_name(const HufOptions *o) { return o && o->tree ? o->tree : "pointer"; }
static void fill_result(HufResult *r, const CoreCod *c, size_t size, double start, double tree_ms) {
    if (!r) return;
    *r = (HufResult){c->length, size, c->payload_size,
        c->payload_size * 8 - (size_t)c->padding, c->crc, c->padding,
        c->symbols, service_now_ms() - start, tree_ms};
}
int huf_service_encode(const char *input, const char *output, const HufOptions *o, HufResult *result) {
    if (result) memset(result, 0, sizeof *result);
    double start = service_now_ms();
    int rc = service_output_available(output);
    if (rc) return rc;
    unsigned char *data = NULL, *payload = NULL, *packed = NULL;
    size_t size = 0, packed_size = 0;
    CoreCod cod = {0}; CoreTree tree = {0}; tree.root = -1;
    char codes[256][256];
    rc = service_read(input, &data, &size, UINT32_MAX);
    if (rc) goto done;
    count_data(data, size, cod.frequencies); cod.length = (uint32_t)size;
    for (int i = 0; i < 256; ++i) if (cod.frequencies[i]) ++cod.symbols;
    double ts = service_now_ms();
    rc = core_tree_build(cod.frequencies, queue_name(o), tree_name(o), &tree);
    double tree_ms = service_now_ms() - ts;
    if (rc) goto done;
    core_tree_codes(&tree, codes);
    rc = core_encode(data, size, codes, &payload, &cod.payload_size, &cod.padding);
    if (rc) goto done;
    cod.payload = payload; cod.crc = core_crc32(data, size);
    rc = core_cod_pack(&cod, &packed, &packed_size);
    if (rc) goto done;
    rc = service_write(output, packed, packed_size);
    if (!rc) fill_result(result, &cod, packed_size, start, tree_ms);
done:
    free(data); free(payload); free(packed); core_tree_free(&tree); return rc;
}
int huf_service_decode(const char *input, const char *output, const HufOptions *o, HufResult *result) {
    if (result) memset(result, 0, sizeof *result);
    double start = service_now_ms();
    int rc = service_output_available(output);
    if (rc) return rc;
    unsigned char *packed = NULL, *data = NULL;
    size_t size = 0;
    CoreCod cod; CoreTree tree = {0}; tree.root = -1;
    rc = service_read(input, &packed, &size, SIZE_MAX);
    if (rc) goto done;
    rc = core_cod_parse(packed, size, &cod);
    if (rc) goto done;
    double ts = service_now_ms();
    rc = core_tree_build(cod.frequencies, queue_name(o), tree_name(o), &tree);
    double tree_ms = service_now_ms() - ts;
    if (rc) goto done;
    /* Reject impossible declared sizes before allocating the restored buffer. */
    char codes[256][256];
    core_tree_codes(&tree, codes);
    uint64_t expected_bits = 0;
    for (int i = 0; i < 256; ++i) expected_bits += (uint64_t)cod.frequencies[i] * strlen(codes[i]);
    if (expected_bits != cod.payload_size * UINT64_C(8) - (unsigned int)cod.padding) {
        rc = HUF_E_BITS; goto done;
    }
    rc = core_decode(cod.payload, cod.payload_size, cod.padding, &tree, cod.length, &data);
    if (rc) goto done;
    if (core_crc32(data, cod.length) != cod.crc) { rc = HUF_E_CRC; goto done; }
    uint32_t freq[256];
    count_data(data, cod.length, freq);
    if (memcmp(freq, cod.frequencies, sizeof freq)) { rc = HUF_E_FREQUENCY; goto done; }
    rc = service_write(output, data, cod.length);
    if (!rc) fill_result(result, &cod, size, start, tree_ms);
done:
    free(packed); free(data); core_tree_free(&tree); return rc;
}
int huf_service_analyze(const char *input, const HufOptions *o, HufAnalysis *r) {
    if (!r) return HUF_E_ARGUMENT;
    memset(r, 0, sizeof *r); r->root = -1;
    uint32_t freq[256];
    int rc = service_frequencies(input, freq, &r->original_size);
    if (rc) return rc;
    CoreTree tree;
    double ts = service_now_ms();
    rc = core_tree_build(freq, queue_name(o), tree_name(o), &tree);
    if (rc) return rc;
    r->tree_ms = service_now_ms() - ts;
    core_tree_codes(&tree, r->codes); core_tree_snapshot(&tree, r->nodes);
    r->node_count = tree.count; r->root = tree.root;
    for (int i = 0; i < 256; ++i) if (freq[i]) {
        r->frequencies[i] = freq[i]; ++r->symbol_count;
        double p = (double)freq[i] / (double)r->original_size;
        r->entropy -= p * log2(p);
        r->encoded_bits += (size_t)freq[i] * strlen(r->codes[i]);
    }
    if (r->original_size) r->average_length = (double)r->encoded_bits / (double)r->original_size;
    if (r->average_length) r->efficiency = r->entropy / r->average_length * 100.0;
    if (r->symbol_count > 1) r->weighted_path_length = r->encoded_bits;
    core_tree_free(&tree); return HUF_OK;
}
