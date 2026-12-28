#ifndef FAKE_UART_H_
#define FAKE_UART_H_

#include <stdint.h>

void     fake_uart_reset(void);
void     fake_uart_script(const uint8_t *bytes, uint32_t len);  /* what the device reads */
const uint8_t *fake_uart_sent(void);                            /* what the device wrote */
uint32_t fake_uart_sent_len(void);

#endif /* FAKE_UART_H_ */