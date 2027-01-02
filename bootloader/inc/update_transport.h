#ifndef UPDATE_TRANSPORT_H
#define UPDATE_TRANSPORT_H

#include <stdint.h>

#define TRANSPORT_MAX_PAYLOAD      60u
#define TRANSPORT_HANDSHAKE_MS  15000u   /* ESP32 cold boot budget */
#define TRANSPORT_FRAME_MS        200u   /* mid-transfer stall     */

typedef enum {
    TRANSPORT_OK                = 0,   /* image received, verified, committed */
    TRANSPORT_NO_UPDATE         = 1,   /* nobody answered — boot normally     */

    /* link */
    TRANSPORT_TIMEOUT           = 2,   /* sender stalled mid-transfer         */
    TRANSPORT_UART_ERROR        = 3,   /* receive overrun                     */

    /* protocol */
    TRANSPORT_BAD_FRAME         = 4,   /* unknown frame type                  */
    TRANSPORT_UNEXPECTED_FRAME  = 5,   /* valid type, wrong state             */
    TRANSPORT_BAD_PAYLOAD_LEN   = 6,   /* DATA len > TRANSPORT_MAX_PAYLOAD    */
    TRANSPORT_INDEX_GAP         = 7,   /* frame index != expected             */

    /* image */
    TRANSPORT_IMAGE_TOO_LARGE   = 8,   /* total_len outside slot bounds       */
    TRANSPORT_SENDER_OVERRUN    = 9,   /* sent more than declared             */
    TRANSPORT_SENDER_INCOMPLETE = 10,  /* sent less than declared             */
    TRANSPORT_VERIFY_FAILED     = 11,  /* image failed verification           */
    TRANSPORT_FLASH_ERROR       = 12,  /* erase or program failed             */
    TRANSPORT_ENGINE_ERROR      = 13   /* engine state bug — unreachable      */
} transport_status;

typedef enum {
    IDLE,
    RECEIVING
} transport_state;

transport_status update_transport_run(void);

#endif /* UPDATE_TRANSPORT_H */