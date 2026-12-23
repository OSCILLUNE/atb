/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_SKINS_H
#define ATB_SKINS_H
#include <stdint.h>
#include "mpc_midi.h"
enum { ATB_SKINS=5 };
struct skin { const char *name; uint32_t bg,normal,selected,ink,hit,muted,accent; };
static const struct skin atb_skins[ATB_SKINS]={
 {"DISCO DADDY",    0x11192d,0x243450,0xdeb770,0xffefcf,0x21172c,0xdec393,0xe7bd70},
 {"PINK DRAMA",     0x2a1325,0x4a2541,0xf393c2,0xffeafa,0x30162a,0xffb5dc,0xfa82bd},
 {"LAVENDER QUEER", 0x1d1833,0x362b55,0xbda2f2,0xf4eaff,0x291e3c,0xd7bafb,0xb69bf3},
 {"GENDERFLUID", 0x141d2b,0x263346,0xf0b6e9,0xf7f5ff,0x241d28,0xeeecff,0xf0b6e9},
 {"FABULOUS AF",    0x0d272a,0x1d3d43,0x9fe5da,0xe6fcfa,0x0d292d,0xbadee0,0xafe8e5}
};
static inline int atb_k3_event(int status,int a,int value,int *skin){
 if(status!=ATB_CONTROL_CHANGE||a!=ATB_K3_CC||value<0||value>127)return 0;
 int zone=value*ATB_SKINS/128;
 /* Two MIDI units of overlap keep a stepped knob from jittering at a boundary. */
 if(zone>*skin&&value<=(((*skin+1)*128+ATB_SKINS-1)/ATB_SKINS)+1)return 1;
 if(zone<*skin&&value>=((*skin*128+ATB_SKINS-1)/ATB_SKINS)-2)return 1;
 *skin=zone;
 return 1;
}
#endif
