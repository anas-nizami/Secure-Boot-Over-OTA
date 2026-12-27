#include "fake_verify.h"

static flash_error_status next_result = FLASH_SUCCESS;
static uint32_t calls;

void fake_verify_set(flash_error_status result)
{
    next_result = result;
}

flash_error_status verify_slot(uint32_t slot_base, const img_header_t *hdr)
{
    (void)slot_base;
    (void)hdr;
    return next_result;
}

uint32_t fake_verify_calls(void) { return calls; }