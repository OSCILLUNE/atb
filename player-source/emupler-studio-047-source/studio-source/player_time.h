/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_PLAYER_TIME_H
#define ATB_PLAYER_TIME_H
#include <stdint.h>
#include <stdbool.h>
/* Defensive upper bound for unreasonable/corrupt container duration metadata.
 * Seven days exceeds ordinary 2GB local audio/video library media needs. */
#define PLAYER_MAX_DURATION_MS INT64_C(604800000)
static inline bool player_duration_valid(int64_t ms){return ms>0&&ms<=PLAYER_MAX_DURATION_MS;}
static inline int64_t player_seek_position(int64_t duration_ms,unsigned value){
 if(!player_duration_valid(duration_ms)||duration_ms<=1)return 0;
 if(value>127)value=127;return ((duration_ms-1)*(int64_t)value+63)/127;
}
static inline int64_t player_pcm_position(int64_t pos){
 if(pos<0)pos=0;if(pos>PLAYER_MAX_DURATION_MS)pos=PLAYER_MAX_DURATION_MS;
 return pos*INT64_C(48);
}
#endif
