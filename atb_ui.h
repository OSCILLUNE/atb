/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_UI_H
#define ATB_UI_H
#include "skins.h"
#include "theme_palette.h"
#include "menu.h"
#include <stdbool.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
enum { ATB_THEME_TOTAL=ATB_SKINS+THEME_COUNT };
static const char* const atb_emu_names[]={"TURQUOISE","PUNCH IN","AMBER CRT","CRIMSON","PHOSPHOR","RAINBOW","PASTEL","MIDNIGHT BLUE","BLACK AND WHITE","MINT","LIME","POCKET CRITTERS","RETRO DASH"};
_Static_assert(sizeof atb_emu_names/sizeof atb_emu_names[0]==THEME_COUNT,"theme names");
static inline struct skin atb_theme(unsigned n){
 if(n<ATB_SKINS)return atb_skins[n];
 if(n>=ATB_THEME_TOTAL)n=ATB_SKINS;
 unsigned i=n-ATB_SKINS;Skin t=themes[i];
 return (struct skin){atb_emu_names[i],t.bg,t.block,t.accent,t.ink,t.bg,t.muted,t.accent};
}
static inline uint32_t nested_ink(struct skin c,bool selected){
 if(!selected)return 0x92deff;
 unsigned r=(c.selected>>16)&255,g=(c.selected>>8)&255,b=c.selected&255;
 return (r*3+g*6+b)>1280?0x0b1b2c:0xa5efff;
}
static inline unsigned atb_knob(unsigned old,unsigned v,unsigned count){
 unsigned zone=v*count/128;
 if(zone>=count)zone=count-1;
 if(old<count&&zone==old+1&&v<((zone*128+count-1)/count)+2)return old;
 if(old<count&&zone+1==old&&v+2>=((old*128+count-1)/count))return old;
 return zone;
}
struct prefs {int fixed,skin,lights,timeout;};
static inline struct prefs atb_defaults(void){return (struct prefs){1,0,0,20};}
static inline int prefs_valid(const struct prefs*p){return (p->fixed==0||p->fixed==1)&&p->skin>=0&&p->skin<ATB_THEME_TOTAL&&p->lights==0&&p->timeout>=0&&p->timeout<=60&&p->timeout%5==0;}
/* Checked integer fields; sscanf %d can wrap overflow into a valid-looking
 * small value on common libc implementations. */
static inline int atb_parse_int_fields(const char*s,int*out,const int*max,size_t count){
 if(!s||!out||!max||!count)return -1;
 for(size_t i=0;i<count;i++){
  if(i&&!isspace((unsigned char)*s))return -1;
  while(isspace((unsigned char)*s))s++;
  if(!isdigit((unsigned char)*s))return -1;
  errno=0;char*end=NULL;long n=strtol(s,&end,10);
  if(errno==ERANGE||end==s||n<0||n>max[i])return -1;
  out[i]=(int)n;s=end;
 }
 while(isspace((unsigned char)*s))s++;
 return *s?-1:0;
}
static inline int prefs_parse(const char*s,struct prefs*p){
 if(!s||strncmp(s,"ATB1",4)||!isspace((unsigned char)s[4]))return -1;
 const int max[]={1,ATB_THEME_TOTAL-1,7,60};int n[4];
 if(atb_parse_int_fields(s+4,n,max,4))return -1;
 struct prefs v={n[0],n[1],0,((n[3]+2)/5)*5};
 if(!prefs_valid(&v))return -1;
 *p=v;return 0;
}
static inline int atb_timeout_remaining(int timeout,bool cancelled,long elapsed){
 if(!timeout||cancelled)return -1;
 long ms=1000L*timeout-elapsed;return ms>0?(int)((ms+999)/1000):0;
}
#endif
