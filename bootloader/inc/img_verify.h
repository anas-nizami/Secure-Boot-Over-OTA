#ifndef IMG_VERIFY_H
#define IMG_VERIFY_H

#include <stdint.h>

typedef enum {
    VERIFY_OK = 0,
    VERIFY_MAGIC_FAILED,
    VERIFY_IMAGE_LENGTH_FAILED,
    VERIFY_HASH_FAILED,
    VERIFY_SIGNATURE_FAILED,
    VERIFY_VERSION_FAILED,
    VERIFY_SUCCESS
} verify_status;

verify_status verify_slot(uint32_t slot_base);

#endif /* IMG_VERIFY_H */