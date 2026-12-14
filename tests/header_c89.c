/* Compile this translation unit as strict C89, independently of the C23 core. */
#include "huf.h"
int header_c89_check(void);
int header_c89_check(void) {
    HufOptions options;
    HufResult result;
    options.queue = "heap";
    options.tree = "pointer";
    return huf_service_encode("unused", "unused", &options, &result);
}
