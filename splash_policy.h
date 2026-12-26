/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_SPLASH_POLICY_H
#define ATB_SPLASH_POLICY_H
#include "mpc_midi.h"
enum splash_action { SPLASH_IGNORE, SPLASH_DISMISS, SPLASH_STOCK };
static inline enum splash_action splash_event(int status,int a,int b,int rows){
 if(!b)return SPLASH_IGNORE;
 if(status==ATB_BUTTON_ON&&a==ATB_STOP)return SPLASH_IGNORE; /* music STOP does not select stock */
 if((status==ATB_CONTROL_CHANGE&&a==ATB_DATA_CC)||
    (status==ATB_BUTTON_ON&&(a==ATB_DATA_PRESS||a==ATB_PLAY)))return SPLASH_DISMISS;
 if(status==ATB_PAD_ON){
  int row=atb_pad_index(a);
  if(row>=0&&row<rows)return SPLASH_DISMISS;
 }
 return SPLASH_IGNORE;
}
#endif
