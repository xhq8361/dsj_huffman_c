#ifndef HUF_SERVICE_INTERNAL_H
#define HUF_SERVICE_INTERNAL_H
#include "core.h"
double service_now_ms(void);
int service_read(const char *path, unsigned char **data, size_t *size, uint64_t limit);
int service_write(const char *path, const unsigned char *data, size_t size);
int service_output_available(const char *path);
int service_frequencies(const char *path, uint32_t freq[256], size_t *length);
#endif
