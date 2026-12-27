#include "fake_verify.h"

static flash_error_status next_result = FLASH_SUCCESS;
static uint32_t           calls;

void fake_verify_set(flash_error_status result)
{
    next_result = result;
    calls       = 0;            /* engine_idle() calls this, so every test starts clean */
}

uint32_t fake_verify_calls(void)
{
    return calls;
}

flash_error_status verify_slot(uint32_t slot_base)
{
    (void)slot_base;
    calls++;
    return next_result;
}