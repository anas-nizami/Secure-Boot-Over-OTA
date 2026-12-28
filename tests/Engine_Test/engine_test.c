#include "update_engine.h"
#include "img_header.h"
#include "fake_flash.h"
#include "flash.h"
#include "fake_verify.h"
#include <stdio.h>
#include <stdint.h>
#include "common_test_infra.h"

/**
 * @brief Return the fake flash, the engine and the fake verifier to a known
 *        idle state. Every test starts here, so no test can inherit another's
 *        leftovers.
 */
static void engine_idle(void)
{
    fake_flash_reset();
    engine_abort();
    fake_verify_set(VERIFY_OK);     /* <- so one test can't poison the next */
}

/**
 * @brief Clear one byte in each slot so that "erased" is observable. An erased
 *        slot and a slot nothing ever touched both read 0xFF, so without this
 *        an erase assertion passes whether or not the erase ran.
 */
static void dirty_slots(void)
{
    fake_flash_write(SLOT_A_ADDR, 0x00);
    fake_flash_write(SLOT_B_ADDR, 0x00);
}

/**
 * @brief With the boot pointer even, slot A is active, so engine_begin erases
 *        slot B and leaves slot A untouched.
 */
static void engine_begin_test_erases_inactive_slot(void)
{
    engine_idle(); 
    dirty_slots();
    engine_status st = engine_begin(1024);

    CHECK(st == ENGINE_OK, "\nBegin should succeed, got Status code : %d", (int)st);

    uint8_t slot_a_byte = fake_flash_read(SLOT_A_ADDR);
    uint8_t slot_b_byte = fake_flash_read(SLOT_B_ADDR);
    CHECK(slot_a_byte == 0x00, "Slot A should be untouched, got %02X", slot_a_byte);
    CHECK(slot_b_byte == 0xFF, "Slot B should be erased, got %02X", slot_b_byte);
}

/**
 * @brief With the boot pointer odd, the target inverts: slot A is erased and
 *        slot B — the one currently booting — is left alone. Catches a slot
 *        expression copied from main.c without inverting it.
 */
static void engine_begin_test_targets_slot_a_when_b_active(void)
{
    engine_idle(); 
    boot_pointer_switch();
    dirty_slots();
    engine_status st = engine_begin(1024);

    CHECK(st == ENGINE_OK, "\nBegin should succeed, got Status code : %d", (int)st);

    uint8_t slot_a_byte = fake_flash_read(SLOT_A_ADDR);
    uint8_t slot_b_byte = fake_flash_read(SLOT_B_ADDR);

    CHECK(slot_a_byte == 0xFF, "Slot A should be erased, got %02X", slot_a_byte);
    CHECK(slot_b_byte == 0x00, "Slot B should be untouched, got %02X", slot_b_byte);
}

/**
 * @brief A second engine_begin while a transfer is already running is refused
 *        with ENGINE_BUSY rather than silently restarting it.
 */
static void engine_begin_test_refuses_second_call(void)
{
    engine_idle(); 

    engine_status st = engine_begin(1024);
    CHECK(st == ENGINE_OK, "\nBegin should succeed, got Status code : %d", (int)st);

    st = engine_begin(1024);
    CHECK(st == ENGINE_BUSY, "second begin should be BUSY, got Status code : %d", (int)st);
}

/**
 * @brief A total_len of exactly the header size carries no body and is refused.
 */
static void engine_begin_test_rejects_header_only_length(void)
{
    engine_idle(); 

    engine_status st = engine_begin(IMG_HEADER_SIZE);
    CHECK(st == ENGINE_BAD_LENGTH, "\nBegin should fail with bad length, got Status code : %d", (int)st);
}

/**
 * @brief A total_len one byte past the slot is refused, so no transfer can be
 *        started that could not fit.
 */
static void engine_begin_test_rejects_oversize_length(void)
{
    engine_idle(); 

    engine_status st = engine_begin(APP_SLOT_SIZE + 1);
    CHECK(st == ENGINE_BAD_LENGTH, "\nBegin should fail with bad length, got Status code : %d", (int)st);
}

/**
 * @brief A total_len of exactly the slot size is legal. Sits on the other side
 *        of the same boundary as the oversize test.
 */
static void engine_begin_test_accepts_exact_slot_size(void)
{
    engine_idle(); 

    engine_status st = engine_begin(APP_SLOT_SIZE);
    CHECK(st == ENGINE_OK, "\nBegin should succeed, got Status code : %d", (int)st);
}

/**
 * @brief engine_chunk without a preceding engine_begin is refused with
 *        ENGINE_NOT_ACTIVE and writes nothing.
 */
static void engine_chunk_test_refuses_without_begin(void)
{
    engine_idle(); 

    uint8_t data[16] = {0};
    engine_status st = engine_chunk(data, sizeof(data));
    CHECK(st == ENGINE_NOT_ACTIVE, "\nChunk should fail without begin, got Status code : %d", (int)st);
}

/**
 * @brief The first chunk lands at the base of the target slot.
 */
static void engine_chunk_test_writes_at_offset_zero(void)
{
    engine_idle(); 
    engine_begin(1024);

    uint8_t data[1] = {0xAB};

    engine_status st = engine_chunk(data, sizeof(data));
    CHECK(st == ENGINE_OK, "\nChunk should succeed, got Status code : %d", (int)st);

    uint8_t read_byte = fake_flash_read(SLOT_B_ADDR + 0);
    CHECK(read_byte == data[0], "Byte 0 mismatch: expected %02X, got %02X", data[0], read_byte);
}

/**
 * @brief A second chunk lands after the first rather than on top of it, and the
 *        first chunk's bytes survive. This is the test that fails if `written`
 *        never advances.
 */
static void engine_chunk_test_appends_at_written_offset(void)
{
    engine_idle(); 
    engine_begin(1024);

    uint8_t first[2]  = { 0xAB, 0xCD };
    uint8_t second[2] = { 0x12, 0x34 };

    engine_chunk(first,  2);
    engine_status st = engine_chunk(second, 2);
    CHECK(st == ENGINE_OK, "second chunk should succeed, got %d", (int)st);

    CHECK(fake_flash_read(SLOT_B_ADDR + 2) == 0x12, "second chunk should land at +2, got %02X", fake_flash_read(SLOT_B_ADDR + 2));
    CHECK(fake_flash_read(SLOT_B_ADDR + 3) == 0x34, "second chunk byte 1 should land at +3, got %02X", fake_flash_read(SLOT_B_ADDR + 3));
    CHECK(fake_flash_read(SLOT_B_ADDR + 0) == 0xAB, "first chunk should survive, got %02X", fake_flash_read(SLOT_B_ADDR + 0));
}

/**
 * @brief A chunk larger than the whole declared transfer is refused before any
 *        byte is programmed.
 */
static void engine_chunk_test_rejects_overrun(void)
{
    engine_idle(); 
    engine_begin(1024);

    uint8_t data[2] = {0xAB, 0xCD};
    
    engine_status st = engine_chunk(data, 2000);
    CHECK(st == ENGINE_OVERRUN, "Chunk should fail with overrun, got Status code : %d", (int)st);
}

/**
 * @brief A chunk that exactly fills the declared length is accepted, the first
 *        and last bytes land, and a further chunk is then refused — proving
 *        `written` ended at exactly total_len.
 */
static void engine_chunk_test_accepts_exact_fill(void)
{
    engine_idle();
    engine_begin(1024);

    uint8_t data[1024] = {0};
    data[0]    = 0xAB;
    data[1023] = 0xCD;

    engine_status st = engine_chunk(data, 1024);
    CHECK(st == ENGINE_OK, "exact fill should succeed, got %d", (int)st);

    CHECK(fake_flash_read(SLOT_B_ADDR + 0) == 0xAB,
          "first byte should land, got %02X", fake_flash_read(SLOT_B_ADDR + 0));
    CHECK(fake_flash_read(SLOT_B_ADDR + 1023) == 0xCD,
          "last byte should land, got %02X", fake_flash_read(SLOT_B_ADDR + 1023));

    CHECK(engine_chunk(data, 1) == ENGINE_OVERRUN,
          "slot is full, a further chunk must refuse");
}

/**
 * @brief One byte past the declared length is refused. The other side of the
 *        boundary that exact_fill accepts.
 */
static void engine_chunk_test_rejects_one_past_end(void)
{
    engine_idle(); 
    engine_begin(1024);

    uint8_t data[2] = {0xAB, 0xCD};
    
    engine_status st = engine_chunk(data, 1025);
    CHECK(st == ENGINE_OVERRUN, "Chunk should fail with one past end, got Status code : %d", (int)st);
}

/**
 * @brief engine_finish without a preceding engine_begin is refused with
 *        ENGINE_NOT_ACTIVE.
 */
static void engine_finish_test_refuses_without_begin(void)
{
    engine_idle(); 

    engine_status st = engine_finish();
    CHECK(st == ENGINE_NOT_ACTIVE, "\nFinish should fail without begin, got Status code : %d", (int)st);
}

/**
 * @brief A complete, verified transfer commits: finish returns OK and the boot
 *        pointer advances by exactly one, so the next boot selects the slot
 *        just written.
 */
static void engine_finish_test_commits_on_success(void)
{
    engine_idle();
    engine_begin(1024);

    uint8_t data[1024] = {0};
    data[0]    = 0xAB;
    data[1023] = 0xCD;
    engine_chunk(data, 1024);

    engine_status st = engine_finish();
    CHECK(st == ENGINE_OK, "finish should succeed, got %d", (int)st);
    CHECK(boot_pointer_get() == 1, "pointer should advance by exactly 1, got %u",
          (unsigned)boot_pointer_get());
}

/**
 * @brief An image that fails verification is not committed: finish reports
 *        ENGINE_VERIFY_FAILED and the boot pointer does not move.
 */
static void engine_finish_test_rejects_unverifiable_image(void)
{
    engine_idle();
    engine_begin(1024);

    uint8_t data[1024] = {0};
    engine_chunk(data, 1024);

    fake_verify_set(VERIFY_SIGNATURE_FAILED);

    engine_status st = engine_finish();
    CHECK(st == ENGINE_VERIFY_FAILED, "finish should reject, got %d", (int)st);
    CHECK(boot_pointer_get() == 0, "pointer must not move, got %u",
          (unsigned)boot_pointer_get());
}

/**
 * @brief A failed finish leaves the engine active. The caller decides whether
 *        to retry or abort, so a second begin is refused with ENGINE_BUSY.
 */
static void engine_finish_test_stays_active_after_failure(void)
{
    engine_idle();
    engine_begin(1024);

    uint8_t data[1024] = {0};
    engine_chunk(data, 1024);

    fake_verify_set(VERIFY_SIGNATURE_FAILED);
    engine_finish();

    engine_status st = engine_begin(1024);
    CHECK(st == ENGINE_BUSY, "engine should stay active after a failed finish, got %d",
          (int)st);
}

int main(void)
{   
    printf("\n1. Starting engine_begin test\n");
    
    engine_begin_test_erases_inactive_slot();
    engine_begin_test_targets_slot_a_when_b_active();
    engine_begin_test_refuses_second_call();
    engine_begin_test_rejects_header_only_length();
    engine_begin_test_rejects_oversize_length();
    engine_begin_test_accepts_exact_slot_size();

    printf("2. Starting engine_chunk Test\n");
    engine_chunk_test_refuses_without_begin();
    engine_chunk_test_writes_at_offset_zero();
    engine_chunk_test_appends_at_written_offset();
    engine_chunk_test_rejects_overrun();
    engine_chunk_test_accepts_exact_fill();
    engine_chunk_test_rejects_one_past_end();

    printf("3. Starting engine_finish Test\n");
    engine_finish_test_refuses_without_begin();
    engine_finish_test_commits_on_success();
    engine_finish_test_rejects_unverifiable_image();
    engine_finish_test_stays_active_after_failure();
    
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