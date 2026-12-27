#include <stdint.h>
#include <img_header.h>
#include <flash.h>          /* for flash_error_status */

flash_error_status verify_slot(uint32_t slot_base, const img_header_t *hdr);