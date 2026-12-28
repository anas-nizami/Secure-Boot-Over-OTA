#ifndef COMMON_TEST_INFRA_H_
#define COMMON_TEST_INFRA_H_

#include <stdint.h>
#include <stdio.h>

static unsigned checks_run;
static unsigned checks_failed;

#define CHECK(cond, ...)                        \
    do {                                        \
        checks_run++;                           \
        if (!(cond)) {                          \
            checks_failed++;                    \
            printf("  FAIL: ");                 \
            printf(__VA_ARGS__);                \
            printf("\n");                       \
        }                                       \
    } while (0)

#endif /* COMMON_TEST_INFRA_H_ */