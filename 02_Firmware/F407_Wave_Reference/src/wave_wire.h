#ifndef WAVE_WIRE_H
#define WAVE_WIRE_H
#include "wave_acq.h"
#include <stddef.h>
/* Magic(2), v/type(2), length/node(4), sequence(4), local time(8), count, records, CRC. */
#define WAVE_FRAME_MAX (23u+26u*WAVE_MAX_SENSORS)
size_t wave_frame(uint8_t *out,size_t cap,const wave_acq *w,const uint8_t *ids,uint16_t node,uint64_t t_round_us);
/* Sequential classic-CAN fragments: [low byte of sequence,index|last,data ...] */
uint8_t wave_can_fragment(const uint8_t *frame,size_t len,uint8_t tag,uint8_t index,uint8_t out[8]);
#endif
