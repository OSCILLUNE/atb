/* SPDX-License-Identifier: GPL-3.0-or-later
 * NO-first two-choice semantics inspired by OSCILLUNE SampleTERM rear power. */
#ifndef ATB_CONFIRM_KEYS_H
#define ATB_CONFIRM_KEYS_H
#include "mpc_midi.h"
#include <stdbool.h>
enum atb_confirm_action { CONFIRM_IGNORE, CONFIRM_REDRAW, CONFIRM_CANCEL, CONFIRM_ACCEPT };
static inline enum atb_confirm_action atb_confirm_event(bool*yes,int status,int key,int value){
 if(!value)return CONFIRM_IGNORE;
 if(status==ATB_CONTROL_CHANGE&&key==ATB_DATA_CC){*yes=value<=64;return CONFIRM_REDRAW;}
 if(status==ATB_BUTTON_ON){
  if(key==ATB_B3)return CONFIRM_CANCEL;
  if(key==ATB_DATA_PRESS)return *yes?CONFIRM_ACCEPT:CONFIRM_CANCEL;
  if(key==ATB_PLUS||key==ATB_MINUS){*yes=key==ATB_PLUS;return CONFIRM_REDRAW;}
 }
 if(status==ATB_PAD_ON){
  int pad=atb_pad_index(key);
  if(pad==0||pad==1){*yes=pad==1;return CONFIRM_REDRAW;}
 }
 return CONFIRM_IGNORE;
}
#endif
