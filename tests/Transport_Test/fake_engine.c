#include "fake_engine.h"
#include <string.h>

static engine_status next_begin, next_chunk, next_finish;
static uint32_t begin_calls, chunk_calls, finish_calls, abort_calls;
static uint32_t last_total_len;
//static uint8_t  received[APP_SLOT_SIZE];   /* or a smaller cap — 4 KB is plenty */
//static uint32_t received_len;
/*
static engine_status engine_begin(total_len)
{
    begin_calls++;
    last_total_len = total_len;
    return next_begin;
}

static engine_status engine_chunk(data, len)
{
    chunk_calls++;
    if((received_len + len) <= sizeof(received))
    {
        //memcpy(&received[received_len], data, len);
        received_len += len;
    }

    return next_chunk;
}

static uint32_t engine_finish()
{
    finish_calls++;
    return next_finish;
}
*/
void engine_abort()
{
    abort_calls++;
}

void fake_engine_reset()
{
    begin_calls = 0;
    chunk_calls = 0;
    finish_calls = 0;
    abort_calls = 0;
    last_total_len = 0;
    next_begin = ENGINE_OK;
    next_chunk = ENGINE_OK;
    next_finish = ENGINE_OK;
}