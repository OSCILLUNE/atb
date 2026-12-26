/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_PLAYER_CONTROLS_H
#define ATB_PLAYER_CONTROLS_H
#include <stdbool.h>
#include <stdint.h>
/* Initial absolute report is only the physical reference. Two ADC steps
 * of cumulative movement are required, so startup and one-step jitter
 * preserve the selected skin or seek position; rejected input leaves the
 * reference unchanged. */
static inline bool player_abs_changed(int *last,unsigned val){
 if(*last<0){*last=(int)val;return false;}
 int d=*last-(int)val;
 if(d>-2&&d<2)return false;
 *last=(int)val;
 return true;
}
static inline bool player_shift_event(bool *shift,unsigned status,unsigned key,unsigned val){
 if(key!=49||(status!=144&&status!=128))return false;
 *shift=status==144&&val!=0;
 return true;
}
static inline void player_seek_cancel(bool *pending,int64_t *deadline){
 *pending=false;*deadline=0;
}
static inline bool player_seek_due(bool pending,int64_t deadline,int64_t now){
 return pending&&now>=deadline;
}
/* Presentation must not stop on advisory container duration. Audio may be
 * queued ahead of the media cursor, while video retains its final frame. */
static inline bool player_drained_end(bool eof,unsigned pcm_count,int64_t pos,int64_t media_end,int64_t drain_end,bool audio_tail){
 int64_t end=media_end>drain_end?media_end:drain_end;
 return eof&&pcm_count==0&&pos>=end+(audio_tail?30:0);
}
/* A decoder may prove an advertised-duration seek is beyond actual PCM
 * by decoding from the origin. This is normal EOF, not an I/O failure.
 * Preserve the requested PLAY/PAUSE state for ordinary successful seeks. */
static inline void player_seek_commit_result(bool ok,bool tail_proven,int64_t tail_ms,
                                             int64_t origin,bool end_before_seek,
                                             bool *playing,bool *error,bool *ended,
                                             int64_t *pos,int64_t *duration){
 /* The decoder's positive actual endpoint is ceil(microseconds/1000),
  * while K1 seeks use integer milliseconds. A one-ms difference is a
  * valid rounded tail, not SEEK FAIL. Both operands must be nonnegative
  * before the subtraction to avoid signed overflow. */
 if(!ok||(tail_proven&&(tail_ms<=0||*pos<0||(tail_ms>*pos&&tail_ms-*pos>1)))){
  *pos=origin;*playing=false;*error=true;*ended=end_before_seek;return;
 }
 *error=false;*ended=tail_proven;
 if(tail_proven){*playing=false;*pos=tail_ms;*duration=tail_ms;}
}
#endif
