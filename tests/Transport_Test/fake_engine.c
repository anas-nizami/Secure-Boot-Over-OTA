#include "fake_engine.h"
#include <string.h>

#define FAKE_ENGINE_CAP 4096u

static engine_status next_begin  = ENGINE_OK;
static engine_status next_chunk  = ENGINE_OK;
static engine_status next_finish = ENGINE_OK;

static verify_status next_verify  = VERIFY_OK;
static uint32_t      target_base  = 0;

static uint32_t begin_calls;
static uint32_t chunk_calls;
static uint32_t finish_calls;
static uint32_t abort_calls;
static uint32_t last_total_len;
static uint8_t  received[FAKE_ENGINE_CAP];
static uint32_t received_len;

/* ---- the substituted engine API — external linkage, no static ---- */

engine_status engine_begin(uint32_t total_len)
{
    begin_calls++;
    last_total_len = total_len;
    return next_begin;
}

engine_status engine_chunk(const uint8_t *data, uint32_t len)
{
    chunk_calls++;
    if (received_len + len <= FAKE_ENGINE_CAP) {
        memcpy(&received[received_len], data, len);
        received_len += len;
    }
    return next_chunk;
}

engine_status engine_finish(void)
{
    finish_calls++;
    return next_finish;
}

void engine_abort(void)
{
    abort_calls++;
}

/* ---- control and observation ---- */

void fake_engine_reset(void)
{
    next_begin     = ENGINE_OK;
    next_chunk     = ENGINE_OK;
    next_finish    = ENGINE_OK;
    begin_calls    = 0;
    chunk_calls    = 0;
    finish_calls   = 0;
    abort_calls    = 0;
    last_total_len = 0;
    received_len   = 0;
    next_verify    = VERIFY_OK;
    target_base    = 0;
    memset(received, 0, sizeof received);
}

void fake_engine_set_begin (engine_status s) { next_begin  = s; }
void fake_engine_set_chunk (engine_status s) { next_chunk  = s; }
void fake_engine_set_finish(engine_status s) { next_finish = s; }

uint32_t       fake_engine_begin_calls(void)    { return begin_calls;    }
uint32_t       fake_engine_last_total_len(void) { return last_total_len; }
uint32_t       fake_engine_chunk_calls(void)    { return chunk_calls;    }
const uint8_t *fake_engine_received(void)       { return received;       }
uint32_t       fake_engine_received_len(void)   { return received_len;   }
uint32_t       fake_engine_finish_calls(void)   { return finish_calls;   }
uint32_t       fake_engine_abort_calls(void)    { return abort_calls;    }

void fake_engine_set_verify(verify_status v)      { next_verify = v; }
void fake_engine_set_target_base(uint32_t base)   { target_base = base; }

verify_status engine_last_verify(void) { return next_verify;    }
uint32_t      engine_target_base(void) { return target_base;    }
uint32_t      engine_written(void)     { return received_len;   }
uint32_t      engine_total_len(void)   { return last_total_len; }