/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_EVENT_FLOW_H
#define ATB_EVENT_FLOW_H
#include "mpc_midi.h"
#include <stdbool.h>
/* Coalesce visual changes: at most 15.6 FPS, never each individual MIDI byte. */
struct atb_redraw {long next;bool pending;};
static inline void atb_redraw_request(struct atb_redraw*p){p->pending=true;}
static inline bool atb_redraw_due(struct atb_redraw*p,long age){
 if(!p->pending||age<p->next)return false;
 p->pending=false;p->next=age+64;return true;
}
/* Handle MIDI real-time interleaving, running status and ignore whole SysEx. */
struct midi_parser {int status,first,have;bool sysex;};
static inline bool atb_midi_byte(struct midi_parser*p,unsigned x,int*st,int*a,int*b){
 if(x>=0xf8)return false;
 if(x==0xf0){p->sysex=true;p->status=0;p->have=0;return false;}
 if(x==0xf7){p->sysex=false;p->status=0;p->have=0;return false;}
 if(p->sysex){if(x<128)return false;p->sysex=false;}
 if(x&128){p->status=x;p->have=0;return false;}
 if(!atb_dispatch_status(p->status))return false;
 if(!p->have){p->first=(int)x;p->have=1;return false;}
 p->have=0;*st=p->status;*a=p->first;*b=(int)x;return true;
}
#endif
