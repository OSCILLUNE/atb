/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_TRANSITION_H
#define ATB_TRANSITION_H
#include "mpc_midi.h"
enum { ATB_SELECTION_MS=800 };
struct transition { int row; long deadline; };
static inline int atb_transition_arm(struct transition *t,int row,long now){
 if(t->row||row<=0)return 0;
 t->row=row;t->deadline=now+ATB_SELECTION_MS;return 1;
}
static inline int atb_transition_wait(const struct transition *t,long now){
 return now<t->deadline?(int)(t->deadline-now):0;
}
static inline int atb_transition_ready(const struct transition *t,long now){
 return t->row&&now>=t->deadline?t->row:0;
}
static inline int atb_transition_cancel(struct transition *t,int status,int a,int b){
 if(!t->row||status!=ATB_BUTTON_ON||a!=ATB_STOP||!b)return 0;
 t->row=0;return 1;
}
#endif
