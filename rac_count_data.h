#ifndef GMO_RAC_COUNT_DATA_H
#define GMO_RAC_COUNT_DATA_H
#include <stdbool.h>
#include <stdint.h>

// Presence is independent of value: zero is a valid RAC count.
typedef struct { bool have_count,have_secondary; int32_t count,secondary; } GMO_RacCounts;
#endif
