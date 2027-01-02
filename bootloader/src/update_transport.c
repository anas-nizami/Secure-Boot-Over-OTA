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

static void put_u32(uint32_t v)
{
    uart_putc((uint8_t)( v        & 0xFFu));
    uart_putc((uint8_t)((v >>  8) & 0xFFu));
    uart_putc((uint8_t)((v >> 16) & 0xFFu));
    uart_putc((uint8_t)((v >> 24) & 0xFFu));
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

static transport_status fail_message(transport_status reason, engine_status e)
{
    /* snapshot before aborting, so the record can't depend on what abort does */
    verify_status v           = engine_last_verify();
    uint32_t      target_base = engine_target_base();
    uint32_t      written     = engine_written();
    uint32_t      total_len   = engine_total_len();

    engine_abort();

    uart_putc('N');
    uart_putc((uint8_t)reason);
    uart_putc((uint8_t)e);
    uart_putc((uint8_t)v);
    put_u32(target_base);
    put_u32(written);
    put_u32(total_len);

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
            return fail_message(st, ENGINE_OK);
        }

        switch (type)
        {
            case 'S':
            {
                if(state != IDLE)
                    return fail_message(TRANSPORT_UNEXPECTED_FRAME, ENGINE_OK);
            
                st = read_bytes(hdr, 4, TRANSPORT_FRAME_MS);
                if(st != TRANSPORT_OK)
                    return fail_message(st, ENGINE_OK);
                uint32_t total_len =  (uint32_t)hdr[0]
                        | ((uint32_t)hdr[1] <<  8)
                        | ((uint32_t)hdr[2] << 16)
                        | ((uint32_t)hdr[3] << 24);

                e = engine_begin (total_len);
                if(e != ENGINE_OK)
                    return fail_message(from_engine(e), e);
                
                state = RECEIVING;
                expected_index = 0;
                uart_putc('A');
                break;
            }
            case 'D':
            {
                if(state != RECEIVING)
                {
                    return fail_message(TRANSPORT_UNEXPECTED_FRAME, ENGINE_OK);
                }
                st = read_bytes(hdr, 3, TRANSPORT_FRAME_MS);
                if(st != TRANSPORT_OK)
                {
                    return fail_message(st, ENGINE_OK);
                }
                uint32_t index = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
                uint32_t len = hdr[2];

                if(len == 0 || len > TRANSPORT_MAX_PAYLOAD)
                    return fail_message(TRANSPORT_BAD_PAYLOAD_LEN, ENGINE_OK);
                
                if(index != expected_index)
                    return fail_message(TRANSPORT_INDEX_GAP, ENGINE_OK);
                
                st = read_bytes(payload, len, TRANSPORT_FRAME_MS);
                if(st != TRANSPORT_OK)
                    return fail_message(st, ENGINE_OK);

                e = engine_chunk(payload, len);
                if(e != ENGINE_OK)
                    return fail_message(from_engine(e), e);

                expected_index++;
                uart_putc('A');
                break;
            }

            case 'E':
            {
                if(state != RECEIVING)
                    return fail_message(TRANSPORT_UNEXPECTED_FRAME, ENGINE_OK);

                e = engine_finish();
                if(e != ENGINE_OK)
                    return fail_message(from_engine(e), e);

                uart_putc('A');
                return TRANSPORT_OK;
                break;
            }

            default:
            {
                return fail_message(TRANSPORT_BAD_FRAME, ENGINE_OK);
                break;
            }
        }
    }
}