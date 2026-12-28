/**
 * @file transport_test.c
 * @author Anas Nizami
 * @brief 
 * @version 0.1
 * @date 2026-12-27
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

/**
 * @brief Build a START frame: 'S' followed by the total transfer length.
 *
 * @param buf        Destination, at least 5 bytes.
 * @param total_len  Header + body in bytes, written little-endian into buf[1..4].
 * @return Bytes written (always 5).
 */
static uint32_t put_start(uint8_t *buf, uint32_t total_len)
{
    buf[0] = 'S';
    buf[1] = (uint8_t)( total_len        & 0xFFu);
    buf[2] = (uint8_t)((total_len >>  8) & 0xFFu);
    buf[3] = (uint8_t)((total_len >> 16) & 0xFFu);
    buf[4] = (uint8_t)((total_len >> 24) & 0xFFu);
    return 5u;
}

/**
 * @brief Build a DATA frame: 'D', frame index, payload length, then the payload.
 *
 * @param buf      Destination, at least 4 + len bytes.
 * @param index    Frame sequence number, written little-endian into buf[1..2].
 * @param payload  Source bytes, copied to buf[4] onward.
 * @param len      Payload length, 0..60.
 * @return Bytes written (4 + len).
 */
static uint32_t put_data(uint8_t *buf, uint16_t index, const uint8_t *payload, uint8_t len)
{
    buf[0] = 'D';
    buf[1] = (uint8_t)( index & 0xFFu);   // little-endian
    buf[2] = (uint8_t)((index >> 8) & 0xFFu);
    buf[3] = len;
    memcpy(&buf[4], payload, len);
    return 4u + (uint32_t)len;
}

/**
 * @brief Build a DONE frame: a single 'E' byte.
 *
 * @param buf  Destination, at least 1 byte.
 * @return Bytes written (always 1).
 */
static uint32_t put_done(uint8_t *buf)
{
    buf[0] = 'E';
    return 1u;
}

/**
 * @brief Compare two byte arrays, reporting index, expected and actual for each
 *        mismatch rather than stopping at the first.
 *
 * @param got     Bytes produced by the code under test.
 * @param expect  Bytes the test requires.
 * @param n       Count to compare; both arrays must hold at least this many.
 * @param what    Short label for the failure message, e.g. "header" or "payload".
 */
static void check_bytes(const uint8_t *got, const uint8_t *expect, uint32_t n, const char *what)
{
    for (uint32_t i = 0; i < n; i++) {
        CHECK(got[i] == expect[i], "%s byte %u: expected %02X, got %02X",
              what, (unsigned)i, expect[i], got[i]);
    }
}

/**
 * @brief put_start writes 'S' and encodes total_len least-significant byte first.
 */
static void put_start_test_encodes_little_endian(void)
{
    uint8_t buf[64];
    uint8_t expected_result[] = {0x53, 0x78,0x56, 0x34, 0x12};
    fake_uart_reset();
    uint32_t len = put_start(buf, 0x12345678);
    CHECK(len == 5u, "\nLen should succeed, Len actual number : %d", (int)len);

    check_bytes(buf, expected_result, 5u, "start");
}

/**
 * @brief put_data writes the four header bytes in order and copies the payload
 *        to offset 4, with the index little-endian.
 */
static void put_data_test_encodes_header_and_payload(void)
{
    uint8_t buf[16];
    uint8_t expected_header[] = {0x44, 0x02,0x01, 0x04};
    uint8_t expected_payload[] = {0xDE, 0xAD,0xBE, 0xEF};

    uint8_t payload[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    uint32_t len = put_data(buf, 0x0102, payload, 4);

    CHECK(len == 8u, "\nHeader and payload Len test should succeed");
    
    check_bytes(&buf[0], expected_header,  4u, "header");
    check_bytes(&buf[4], expected_payload, 4u, "payload");
}

/**
 * @brief put_done writes exactly one byte, 'E'.
 */
static void put_done_test_encodes_single_byte(void)
{
    uint8_t buf[2];
    uint8_t n = put_done(buf);
    CHECK(n == 1, "Put done return value failed");
    CHECK(buf[0] == 0x45, "Buff value 0 failed");  //-- Ascii value of 'E'
}

/**
 * @brief Scripted bytes are returned one at a time, in the order supplied.
 */
static void uart_getc_timeout_test_reads_scripted_bytes_in_order(void)
{
    uint8_t buf[8];
    uint8_t b;

    fake_uart_reset();
    uint32_t n = put_start(buf, 0x12345678);
    fake_uart_script(buf, n);              /* <- this belongs here */

    for (uint32_t i = 0; i < n; i++) {
        CHECK(uart_getc_timeout(100, &b) == UART_OK, "read %u should succeed", i);
        CHECK(b == buf[i], "byte %u: expected %02X, got %02X", i, buf[i], b);
    }
}

/**
 * @brief Once the script is exhausted the fake reports UART_TIMEOUT instead of
 *        returning stale bytes. The drain loop is asserted too, so the test
 *        cannot pass by timing out on the very first read.
 */
static void uart_getc_timeout_test_returns_timeout_when_exhausted(void)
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

/**
 * @brief Every byte passed to uart_putc is recorded, including non-ASCII values
 *        such as a NAK reason code.
 */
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

/**
 * @brief fake_uart_reset clears both directions — the script to be read and the
 *        record of what was sent — so one test cannot leak state into the next.
 */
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
        printf("**ALL TRANSPORT TESTS PASSED!**\n\n");
        printf("\033[0m");
        return 0;
    }else
    {
        printf("\033[1;31m");
        printf("**ONE OR MORE TRANSPORT TESTS FAILED!**\n\n");
        printf("\033[0m");
        return 1;
    }
}