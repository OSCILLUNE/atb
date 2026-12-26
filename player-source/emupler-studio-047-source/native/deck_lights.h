/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_DECK_LIGHTS_H
#define EMUPLER_DECK_LIGHTS_H
#include "sampleterm_light_patterns.h"

static const char *const deck_light_labels[]={
 "RAINBOW WAVE","PASTEL SWEEP","COMET","STARFIELD","CAMPFIRE","EMUPLER SCROLL","OFF","BRAID"
};
enum { DECK_BANK_COUNT=8, DECK_KEYS_OFFSET=PAD_LIGHT_COUNT*12,
 DECK_BANK_OFFSET=DECK_KEYS_OFFSET+BUTTON_LIGHT_COUNT*3,
 DECK_FADER_OFFSET=DECK_BANK_OFFSET+DECK_BANK_COUNT*3,
 DECK_LIGHT_BYTES=DECK_FADER_OFFSET+12,
 DECK_METER_COUNT=2, DECK_METER_CC_START=83,
 DECK_LIGHT_CAPACITY=DECK_LIGHT_BYTES+DECK_METER_COUNT*3 };
typedef struct {
 unsigned mode, frame;
 int64_t next;
 size_t sent, len;
 unsigned char meters[DECK_METER_COUNT];
 unsigned char bytes[DECK_LIGHT_CAPACITY];
} DeckLights;

/* Device wire format: Akai vendor header, RGB-set command, pad index, 7-bit R/G/B. */
static inline void pad_color_msg(unsigned char out[12], int pad, int red, int green, int blue)
{
    const unsigned char message[12] = {
        0xf0, 0x47, 0x7f, 0x5c, 0x65, 0x00, 0x04,
        (unsigned char)(pad==16?16:(pad & 15)), (unsigned char)(red & 127),
        (unsigned char)(green & 127), (unsigned char)(blue & 127), 0xf7
    };
    memcpy(out, message, sizeof message);
}

/* Bottom is off; top is the lettering. Hysteresis gates noisy thresholds. */
static unsigned deck_fader_mode(unsigned current,unsigned val,bool observed){
 const unsigned bins[]={LIGHT_OFF,LIGHT_RAINBOW,LIGHT_PASTEL,LIGHT_COMET,LIGHT_STARS,LIGHT_FIRE,LIGHT_BRAID,LIGHT_SCROLL};
 const unsigned width=128u;
 if(val>=width)val=width-1;
 unsigned slot=val*LIGHT_COUNT/width;
 if(observed){
   unsigned prev=0;
   while(prev<LIGHT_COUNT&&bins[prev]!=current)++prev;
   if(prev<LIGHT_COUNT){
     unsigned low=(prev*width+LIGHT_COUNT-1)/LIGHT_COUNT;
     unsigned high=((prev+1)*width+LIGHT_COUNT-1)/LIGHT_COUNT;
     if((int)val>=(int)low-2&&val<high+2)return current;
   }
 }
 return bins[slot];
}
static void deck_cc(unsigned char *dst,unsigned cc,unsigned value){
 dst[0]=0xb0;dst[1]=(unsigned char)cc;dst[2]=(unsigned char)value;
}
/* Bank letters are decorative only on the deck itself. Game-list page
 * indicators remain static, and OFF still leaves the whole decorative frame dark. */
static unsigned deck_bank_fx(unsigned mode,unsigned frame,unsigned lamp){
 switch(mode){
 case LIGHT_BRAID:{
  unsigned v=braid_wave(frame+48-5*lamp);
  return v>=10?8:v>=6?1:0;
 }
 case LIGHT_RAINBOW:
  return 1; /* steady and dim, like the surrounding keys */
 case LIGHT_PASTEL: {
  unsigned p=(frame+lamp*4)%40;return p>=14&&p<=24?8:p>=7&&p<=31?1:0;
 }
 case LIGHT_COMET:{
  static const unsigned orbit[DECK_BANK_COUNT]={4,5,6,7,3,2,1,0}; /* EFGHDCBA */
  unsigned step=(frame/3u)%DECK_BANK_COUNT;
  return lamp==orbit[step]?8:0;
 }
 case LIGHT_STARS:{
  unsigned p=(frame+lamp*11)%47;return p==8u+lamp?8:p>=6u+lamp&&p<=11u+lamp?1:0;
 }
 case LIGHT_FIRE:{
  unsigned flame=light_hash((frame/3u)*13u+lamp*7u)%8u;
  return flame>lamp?(flame>lamp+2?8:1):0;
 }
 case LIGHT_SCROLL:{
  /* Keep the trailing pair on across the handoff; do not pulse it again.
   * If the hardware treats low and high CC alike, the shorter overlap
   * still makes a continuous tail rather than a second full flash. */
  unsigned pair=lamp%4u,pos=frame%23u,active=pos/5u;
  if(active<4u&&pair==active)return 8;
  return active&&pair==active-1u&&pos%5u<2u?1:0;
 }
 default:return 0;
 }
}
/* Five fixed LEDs per side: green 0/1/2, amber 3, red 4. */
static unsigned deck_meter_fx(unsigned mode,unsigned frame,unsigned side){
 switch(mode){
 case LIGHT_BRAID:{
  unsigned v=braid_wave(frame+24*side+5);
  return (1u<<((v*5+6)/12))-1;
 }
 case LIGHT_RAINBOW:
    return 1u|(((frame/10u)%2u==side&&frame%10u<4u)?8u:0u);
 case LIGHT_PASTEL: {
    struct pad_rgb l=pastel_pixel(frame,12),r=pastel_pixel(frame,15),p=side?r:l;
    bool green=(l.g>l.r+7u&&l.g>l.b+9u)||(r.g>r.r+7u&&r.g>r.b+9u);
    unsigned mask=green&&frame%6u<2u?1u:0u;
    if(p.r>p.b+14u&&p.g>p.b+14u&&frame%6u<2u)mask|=8u;
    return mask;
 }
 case LIGHT_COMET:{
    static const unsigned levels[10]={1,2,4,8,16,16,8,4,2,1};
    unsigned at=(frame/3u)%10u;
    return (at>=5u)==side?levels[at]:0u;
 }
 case LIGHT_STARS:{
    unsigned step=frame%97u,cycle=frame/97u;
    return !side&&!button_light_value(LIGHT_STARS,frame,19,0)&&
      (step==17u||((cycle&1u)&&step==19u))?4u:0u;
 }
 case LIGHT_FIRE:{
    unsigned spark=light_hash((frame/2u)*13u+side*7u)%7u;
    return spark==0?0u:spark<5?8u:24u;
 }
 case LIGHT_SCROLL:{
    static const unsigned dance[][2]={{1,0},{0,8},{4,1},{0,0},{16,2},{2,0},
                                      {0,4},{8,16},{0,0},{4,0},{0,2},{1,4}};
    return dance[(frame/5u)%12u][side];
 }
 default:return 0;
 }
}
static void deck_light_frame(DeckLights *l,unsigned mode,bool animate_buttons,
                            const unsigned char keys[128],unsigned bank_mask){
 for(unsigned p=0;p<PAD_LIGHT_COUNT;p++){
    const struct pad_rgb c=pad_light_pixel(mode,l->frame,p);
    pad_color_msg(l->bytes+12*p,(int)p,c.r,c.g,c.b);
 }
 for(unsigned i=0;i<BUTTON_LIGHT_COUNT;i++){
    unsigned cc=button_lights[i].cc;
    deck_cc(l->bytes+DECK_KEYS_OFFSET+i*3,cc,
       animate_buttons&&!(cc==35&&keys[cc])?button_light_value(mode,l->frame,i,0):keys[cc]);
 }
 for(unsigned i=0;i<DECK_BANK_COUNT;i++)
    deck_cc(l->bytes+DECK_BANK_OFFSET+3*i,57+i,bank_mask&(1u<<i)?8:
       animate_buttons&&!bank_mask?deck_bank_fx(mode,l->frame,i):0);
 const struct pad_rgb f=fader_light_pixel(mode,l->frame);
 pad_color_msg(l->bytes+DECK_FADER_OFFSET,FADER_LIGHT_INDEX,f.r,f.g,f.b);
 /* Display only, no input gain or routing changes. Measured AC50 mapping:
  * https://github.com/keremimo/sample-base/blob/main/docs/HARDWARE.md#lights */
 l->sent=0;l->len=DECK_LIGHT_BYTES;
 for(unsigned i=0;i<DECK_METER_COUNT;i++){
    unsigned meter=animate_buttons?deck_meter_fx(mode,l->frame,i):0;
    if(meter==l->meters[i])continue;
    deck_cc(l->bytes+l->len,DECK_METER_CC_START+i,meter);
    l->len+=3;l->meters[i]=(unsigned char)meter;
 }
}
/* Do not interleave CC packets with a partly written RGB SysEx frame. */
static void deck_light_send(int fd,DeckLights *l){
 if(l->sent==l->len)return;
 ssize_t written=write(fd,l->bytes+l->sent,l->len-l->sent);
 if(written>0)l->sent+=(size_t)written;
}
static inline void deck_light_blank(int fd,DeckLights *l){
 const struct timespec delay={.tv_nsec=5000000L};
 const unsigned char keys[128]={0};
 for(unsigned i=0;l->sent<l->len&&i<12;i++){
   deck_light_send(fd,l);
   if(l->sent<l->len)nanosleep(&delay,NULL);
 }
 if(l->sent<l->len)return;
 deck_light_frame(l,LIGHT_OFF,false,keys,0);
 for(unsigned i=0;l->sent<l->len&&i<12;i++){
   deck_light_send(fd,l);
   if(l->sent<l->len)nanosleep(&delay,NULL);
 }
}
#endif
