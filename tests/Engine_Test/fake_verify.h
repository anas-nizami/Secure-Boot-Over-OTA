#ifndef FAKE_VERIFY_H
#define FAKE_VERIFY_H

#include <stdint.h>
#include <img_verify.h>

void     fake_verify_set(flash_error_status result);
uint32_t fake_verify_calls(void);

#endif /* FAKE_VERIFY_H */