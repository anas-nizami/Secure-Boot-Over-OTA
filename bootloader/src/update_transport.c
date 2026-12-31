#include "update_engine.h"
#include "update_transport.h"
#include "uart.h"

static transport_status from_engine(engine_status e)
{
    switch (e) {
        case ENGINE_BAD_LENGTH:    return TRANSPORT_IMAGE_TOO_LARGE;
        case ENGINE_OVERRUN:       return TRANSPORT_SENDER_OVERRUN;
        case ENGINE_INCOMPLETE:    return TRANSPORT_SENDER_INCOMPLETE;
        case ENGINE_VERIFY_FAILED: return TRANSPORT_VERIFY_FAILED;
        case ENGINE_FLASH_ERROR:   return TRANSPORT_FLASH_ERROR;
        default:                   return TRANSPORT_ENGINE_ERROR;
    }
}

/* every read goes through one place, so the UART -> transport
   error mapping exists exactly once */

static transport_status read_bytes(uint8_t *dst, uint32_t n, uint32_t timeOut)
{
    for(uint32_t i = 0; i < n; i++)
    {
        uart_status status = uart_getc_timeout(timeOut, &dst[i]);
        if(status == UART_TIMEOUT)
            return TRANSPORT_TIMEOUT;
        
        if(status == UART_OVERRUN)
            return TRANSPORT_UART_ERROR;
    }
    return TRANSPORT_OK;
}

static transport_status fail_message(transport_status reason)
{
    engine_abort();
    uart_putc('N');
    uart_putc((uint8_t)reason);
    return reason;
}

transport_status update_transport_run(void)
{
    transport_state state = IDLE;
    uint32_t expected_index = 0;
    uint8_t type;

    uint8_t payload[TRANSPORT_MAX_PAYLOAD];
    uint8_t hdr[4];

    while(1)
    {
        uint32_t timeOut = (state == IDLE) ? TRANSPORT_HANDSHAKE_MS : TRANSPORT_FRAME_MS;
        transport_status st = read_bytes(&type, 1, timeOut);
        engine_status e;

        if(st == TRANSPORT_TIMEOUT && state == IDLE)
        {
            return TRANSPORT_NO_UPDATE;          // the only path that must not NAK
        }

        if(st != TRANSPORT_OK)
        {
            return fail_message(st);
        }

        switch (type)
        {
            case 'S':
            {
                if(state != IDLE)
                    return fail_message(TRANSPORT_UNEXPECTED_FRAME);
            
                st = read_bytes(hdr, 4, TRANSPORT_FRAME_MS);
                if(st != TRANSPORT_OK)
                    return fail_message(st);
                uint32_t total_len =  (uint32_t)hdr[0]
                        | ((uint32_t)hdr[1] <<  8)
                        | ((uint32_t)hdr[2] << 16)
                        | ((uint32_t)hdr[3] << 24);

                e = engine_begin (total_len);
                if(e != ENGINE_OK)
                    return fail_message(from_engine(e));
                
                state = RECEIVING;
                expected_index = 0;
                uart_putc('A');
                break;
            }
            case 'D':
            {
                if(state != RECEIVING)
                {
                    return fail_message(TRANSPORT_UNEXPECTED_FRAME);
                }
                st = read_bytes(hdr, 3, TRANSPORT_FRAME_MS);
                if(st != TRANSPORT_OK)
                {
                    return fail_message(st);
                }
                uint32_t index = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
                uint32_t len = hdr[2];

                if(len == 0 || len > TRANSPORT_MAX_PAYLOAD)
                    return fail_message(TRANSPORT_BAD_PAYLOAD_LEN);
                
                if(index != expected_index)
                    return fail_message(TRANSPORT_INDEX_GAP);
                
                st = read_bytes(payload, len, TRANSPORT_FRAME_MS);
                if(st != TRANSPORT_OK)
                    return fail_message(st);

                e = engine_chunk(payload, len);
                if(e != ENGINE_OK)
                    return fail_message(from_engine(e));

                expected_index++;
                uart_putc('A');
                break;
            }

            case 'E':
            {
                if(state != RECEIVING)
                    return fail_message(TRANSPORT_UNEXPECTED_FRAME);

                e = engine_finish();
                if(e != ENGINE_OK)
                    return fail_message(from_engine(e));

                uart_putc('A');
                return TRANSPORT_OK;
                break;
            }

            default:
            {
                return fail_message(TRANSPORT_BAD_FRAME);
                break;
            }
        }
    }
}