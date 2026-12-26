/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_MPC_MIDI_H
#define ATB_MPC_MIDI_H
enum {
 ATB_BUTTON_ON=0x90, ATB_PAD_ON=0x99, ATB_CONTROL_CHANGE=0xb0,
 ATB_DATA_CC=100, ATB_K3_CC=18, ATB_FADER_CC=20, ATB_VOLUME_CC=19,
 ATB_STOP=81, ATB_PLAY=82, ATB_DATA_PRESS=111, ATB_SHIFT=49, ATB_PAD_BANK=35, ATB_SAMPLE_SELECT=36, ATB_SAMPLE=6, ATB_B1=12, ATB_B2=13, ATB_B3=14, ATB_MINUS=55, ATB_PLUS=54, ATB_BUTTON_OFF=0x80
};
/* EMUPLER controller_map.h MPC SAMPLE pad assignments, rows 1–8.
 * Pads emit on channel 10; the channel 1 PLAY note overlaps pad 4. */
static inline int atb_pad_index(int note){
 static const unsigned char notes[]={37,36,42,82,40,38,46,44};
 for(int i=0;i<8;i++)if(notes[i]==note)return i;
 return -1;
}
static inline int atb_dispatch_status(int status){
 return status==ATB_BUTTON_ON||status==ATB_BUTTON_OFF||status==ATB_PAD_ON||status==ATB_CONTROL_CHANGE;
}
#endif
