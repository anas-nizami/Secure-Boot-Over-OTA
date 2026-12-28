#include "fake_uart.h"
#include <stdint.h>
#include <string.h>
#include <uart.h>

static uint8_t  script[64 * 1024];   
static uint32_t script_len, script_pos;
static uint8_t  sent[64 * 1024];     
static uint32_t sent_len;

void fake_uart_reset(void)
{
    script_len = 0;
    script_pos = 0;
    sent_len   = 0;
}

void fake_uart_script(const uint8_t *bytes, uint32_t len)
{
    if (len > sizeof(script)) { len = sizeof(script); }
    memcpy(script, bytes, len);
    script_len = len;
    script_pos = 0;
}

const uint8_t *fake_uart_sent(void)     { return sent; }
uint32_t       fake_uart_sent_len(void) { return sent_len; }

uart_status uart_getc_timeout(uint32_t timeout_ms, uint8_t *out_c)
{
    (void)timeout_ms;                   /* never sleeps - the point of the fake */

    if (script_pos >= script_len) {
        return UART_TIMEOUT;
    }

    *out_c = (uint8_t)script[script_pos++];
    return UART_OK;
}

void uart_putc(char c)
{
    if (sent_len < sizeof(sent)) {
        sent[sent_len++] = (uint8_t)c;
    }
}