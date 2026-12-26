/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_DECK_LIGHTS_H
#define ATB_DECK_LIGHTS_H
/* Existing tested AC50 wire packet; no imported animation implementation. */
enum { ATB_PAD_COUNT=16,ATB_BANK_COUNT=8,ATB_FADER_INDEX=16 };
static const unsigned char atb_button_cc[]={9,11,55,54,49,35,36,53,1,0,74,40,6,7,75,43,73,80,81,82};
static inline void pad_color_msg(unsigned char out[12],int pad,int r,int g,int b){
 const unsigned char msg[]={0xf0,0x47,0x7f,0x5c,0x65,0,4,(unsigned char)pad,(unsigned char)r,(unsigned char)g,(unsigned char)b,0xf7};
 memcpy(out,msg,12);
}
static inline void deck_cc(unsigned char *dst,unsigned cc,unsigned value){dst[0]=0xb0;dst[1]=(unsigned char)cc;dst[2]=(unsigned char)value;}
/* 3 is the red die on the existing ERASE bicolour encoding; single LEDs level 1. */
static inline unsigned atb_button_value(unsigned cc,bool erase,bool nav,bool bank,bool active,bool hide,bool show){
 if(!active)return 0;
 switch(cc){
 case 9:return erase?3:0;
 case 55:case 54:return nav?1:0;
 case 35:return bank?1:0;
 case 36:return hide?1:0;
 case 6:return show?4:0; /* SAMPLE: pink combined die when Player available */

 case 49:case 81:case 82:return 1;
 default:return 0;
 }
}
#endif
