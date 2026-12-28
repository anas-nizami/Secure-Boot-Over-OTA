/**
 * @file transport_test.c
 * @author Anas Nizami
 * @brief 
 * @version 0.1
 * @date 2026-12-27
 * 
 *
  ----------------                   -----------
  uint8_t buf[...]                   static uint8_t script[64*1024]
  (test assembles frames here)       (the fake's private copy)
          |
          +-- fake_uart_script(buf, n) --> memcpy into script[]
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "uart.h"
#include "fake_uart.h"
#include "common_test_infra.h"

static uint32_t put_start(uint8_t *buf, uint32_t total_len)
{
    buf[0] = 'S';
    buf[1] = (uint8_t)( total_len        & 0xFFu);
    buf[2] = (uint8_t)((total_len >>  8) & 0xFFu);
    buf[3] = (uint8_t)((total_len >> 16) & 0xFFu);
    buf[4] = (uint8_t)((total_len >> 24) & 0xFFu);
    return 5u;
}

static uint32_t put_data(uint8_t *buf, uint16_t index, const uint8_t *payload, uint8_t len)
{
    buf[0] = 'D';
    buf[1] = (uint8_t)( index & 0xFFu);   // little-endian
    buf[2] = (uint8_t)((index >> 8) & 0xFFu);
    buf[3] = len;
    memcpy(&buf[4], payload, len);
    return 4u + (uint32_t)len;
}

static uint32_t put_done(uint8_t *buf)
{
    buf[0] = 'E';
    return 1u;
}

static void check_bytes(const uint8_t *got, const uint8_t *expect, uint32_t n, const char *what)
{
    for (uint32_t i = 0; i < n; i++) {
        CHECK(got[i] == expect[i], "%s byte %u: expected %02X, got %02X",
              what, (unsigned)i, expect[i], got[i]);
    }
}

static void put_start_test_encodes_little_endian()
{
    uint8_t buf[64];
    uint8_t expected_result[] = {0x53, 0x78,0x56, 0x34, 0x12};
    fake_uart_reset();
    uint32_t len = put_start(buf, 0x12345678);
    fake_uart_script(buf, len);
    CHECK(len == 5u, "\nLen should succeed, Len actual number : %d", (int)len);

    for(int i = 0; i < 5; i++)
    {
        CHECK(buf[i] == expected_result[i], "\nWrite should succeed");
    }
}

static void put_data_test_encodes_header_and_payload()
{
    uint8_t buf[16];
    uint8_t expected_header[] = {0x44, 0x02,0x01, 0x04};
    uint8_t expected_payload[] = {0xDE, 0xAD,0xBE, 0xEF};

    uint8_t payload[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    uint32_t len = put_data(buf, 0x0102, payload, 4);

    CHECK(len == 8u, "\nHeader and payload Len test should succeed");
    
    for(int i = 0; i < 4; i++)
    {
        CHECK(buf[i] == expected_header[i], "\nHeader check failed"); //'D', index low, index high, len
    }

    for(int i = 4; i < 8; i++)
    {
        CHECK(buf[i] == expected_payload[i], "\nPayload check failed");
    }

}

static void put_done_test_encodes_single_byte()
{
    uint8_t buf[2];
    uint8_t n = put_done(buf);
    CHECK(n == 1, "Put done return value failed");
    CHECK(buf[0] == 0x45, "Buff value 0 failed");  //-- Ascii value of 'E'
}

static void uart_getc_timeout_test_reads_scripted_bytes_in_order(void)
{
    uint8_t buf[8];
    uint8_t b;

    fake_uart_reset();
    uint32_t n = put_start(buf, 0x12345678);
    fake_uart_script(buf, n);

    for (uint32_t i = 0; i < n; i++) {
        CHECK(uart_getc_timeout(100, &b) == UART_OK, "read %u should succeed", i);
        CHECK(b == buf[i], "byte %u: expected %02X, got %02X", i, buf[i], b);
    }
}

static void uart_getc_timeout_test_returns_timeout_when_exhausted()
{
    uint8_t buf[5] = { 0x11, 0x22, 0x33, 0x44, 0x55 };
    uint8_t b;
    fake_uart_reset();
    fake_uart_script(buf, 5);

    for (uint32_t i = 0; i < 5; i++) {
        CHECK(uart_getc_timeout(100, &b) == UART_OK, "drain read %u should succeed", i);
    }

    CHECK(uart_getc_timeout(100, &b) == UART_TIMEOUT, "sixth read should time out");

}

static void uart_putc_test_records_sent_bytes(void)
{
    const uint8_t expect[3] = { 0x41, 0x4E, 0x03 };

    fake_uart_reset();
    uart_putc('A');
    uart_putc('N');
    uart_putc(0x03);

    CHECK(fake_uart_sent_len() == 3u, "expected 3 bytes sent, got %u",
          (unsigned)fake_uart_sent_len());
    check_bytes(fake_uart_sent(), expect, 3u, "sent");
}

static void fake_uart_reset_test_clears_both_buffers(void)
{
    uint8_t buf[5] = { 0x11, 0x22, 0x33, 0x44, 0x55 };
    uint8_t b;

    fake_uart_script(buf, 5u);
    uart_putc('A');

    fake_uart_reset();

    CHECK(fake_uart_sent_len() == 0u, "sent buffer should be empty, has %u",
          (unsigned)fake_uart_sent_len());
    CHECK(uart_getc_timeout(100, &b) == UART_TIMEOUT, "script should be empty after reset");
}

int main()
{
    printf("\nTransport tests begin\n");
    put_start_test_encodes_little_endian();
    put_data_test_encodes_header_and_payload();
    put_done_test_encodes_single_byte();
    uart_getc_timeout_test_reads_scripted_bytes_in_order();
    uart_getc_timeout_test_returns_timeout_when_exhausted();
    uart_putc_test_records_sent_bytes();
    fake_uart_reset_test_clears_both_buffers();

    printf("\033[38;5;208m\n%u checks, %u failures\n\033[0m\n", checks_run, checks_failed);

    if (checks_failed == 0) {
        printf("\033[1;32m");
        printf("**ALL ENGINE TESTS PASSED!**\n\n\n");
        printf("\033[0m");
        return 0;
    }else
    {
        printf("\033[1;31m");
        printf("**ONE OR MORE ENGINE TESTS FAILED!**\n\n\n");
        printf("\033[0m");
        return 1;
    }
}