#include "fake_verify.h"

static verify_status next_result = VERIFY_OK;
static uint32_t      calls;

void fake_verify_set(verify_status result)
{
    next_result = result;
    calls       = 0;
}

verify_status verify_slot(uint32_t slot_base)
{
    (void)slot_base;
    calls++;
    return next_result;
}