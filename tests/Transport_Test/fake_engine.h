/* fake_engine.h */
#ifndef FAKE_ENGINE_H
#define FAKE_ENGINE_H

#include <stdint.h>
#include "update_engine.h"

void fake_engine_reset(void);
void fake_engine_set_begin (engine_status s);
void fake_engine_set_chunk (engine_status s);
void fake_engine_set_finish(engine_status s);

uint32_t fake_engine_begin_calls(void);
uint32_t fake_engine_last_total_len(void);
uint32_t fake_engine_chunk_calls(void);
const uint8_t *fake_engine_received(void);
uint32_t fake_engine_received_len(void);
uint32_t fake_engine_finish_calls(void);
uint32_t fake_engine_abort_calls(void);
void fake_engine_set_verify(verify_status v);
void fake_engine_set_target_base(uint32_t base);

#endif