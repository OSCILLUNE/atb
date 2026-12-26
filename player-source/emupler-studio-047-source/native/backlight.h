/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_BACKLIGHT_H
#define EMUPLER_BACKLIGHT_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
/* AC50 stock 1.4.0.8 FIT /backlight: pwm-backlight, indexes 0..6.
 * Use only the kernel backlight class, never unbind it or access PWM directly. */
#define EMU_BL_CLASS "/sys/class/backlight/backlight"
#define EMU_BL_STATE "/run/emupler-sd-qa/state"
enum { EMU_LCD_CC=17, EMU_BL_MAX=6, EMU_BL_STEP_CC=10, EMU_BL_STEP_MS=90 };
typedef struct {
 const char *path;
 int current,last_cc,pending;
 int64_t next;
 bool enabled,observed;
} EmuBacklight;
static inline bool bl_path(char out[4096],const char *dir,const char *name){
 if(!dir||dir[0]!='/')return false;
 int n=snprintf(out,4096,"%s/%s",dir,name);return n>0&&n<4096;
}
static inline ssize_t bl_read(const char *dir,const char *name,char out[32]){
 char path[4096]; if(!bl_path(path,dir,name))return -1;
 int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK); if(fd<0)return -1;
 ssize_t n=read(fd,out,31);close(fd);if(n>=0)out[n]=0;return n;
}
static inline int bl_number(const char *dir,const char *name){
 char value[32],*end;
 if(bl_read(dir,name,value)<=0||value[0]<'0'||value[0]>'9')return -1;
 long n=strtol(value,&end,10);
 while(*end=='\n'||*end=='\r'||*end==' '||*end=='\t')end++;
 return *end||n<0||n>EMU_BL_MAX?-1:(int)n;
}
static inline int bl_probe(const char *dir){
 char type[32];
 if(bl_read(dir,"type",type)<=0||strcmp(type,"raw\n")||bl_number(dir,"max_brightness")!=EMU_BL_MAX)return -1;
 return bl_number(dir,"brightness");
}
static inline bool bl_write_value(const char *path,int level,int flags){
 int fd=open(path,O_WRONLY|O_CLOEXEC|O_NOFOLLOW|flags,0600);
 if(fd<0)return false;
 char v[3]={(char)('0'+level),'\n',0};
 bool ok=write(fd,v,2)==2;return close(fd)==0&&ok;
}
static inline bool bl_capture(const char *dir,const char *state){
 char snapshot[4096];
 int current=bl_probe(dir);
 return current>=0&&bl_path(snapshot,state,"backlight-snapshot")&&
        bl_write_value(snapshot,current,O_CREAT|O_EXCL);
}
static inline bool bl_restore(const char *dir,const char *state){
 char path[4096],snap[4096];
 int current=bl_probe(dir),original=bl_number(state,"backlight-snapshot");
 if(current<0||original<0||!bl_path(path,dir,"brightness")||
    !bl_path(snap,state,"backlight-snapshot"))return false;
 if(current!=original&&!bl_write_value(path,original,0))return false;
 return unlink(snap)==0;
}
static inline EmuBacklight bl_begin(const char *dir,const char *state){
 int current=bl_probe(dir);
 return (EmuBacklight){.path=dir,.current=current,
   .enabled=current>=0&&bl_number(state,"backlight-snapshot")>=0};
}
static inline void bl_knob(EmuBacklight *b,unsigned value){
 if(!b->enabled||value>127)return;
 if(!b->observed){b->observed=true;b->last_cc=(int)value;return;}
 int delta=(int)value-b->last_cc;b->last_cc=(int)value;
 if(delta>EMU_BL_STEP_CC)delta=EMU_BL_STEP_CC;
 if(delta< -EMU_BL_STEP_CC)delta= -EMU_BL_STEP_CC;
 if((b->current>=EMU_BL_MAX&&delta>0)||(b->current<=1&&b->current>=1&&delta<0))return;
 b->pending+=delta;
 if(b->pending>2*EMU_BL_STEP_CC)b->pending=2*EMU_BL_STEP_CC;
 if(b->pending< -2*EMU_BL_STEP_CC)b->pending= -2*EMU_BL_STEP_CC;
}
static inline void bl_tick(EmuBacklight *b,int64_t now){
 if(!b->enabled||now<b->next)return;
 int d=b->pending>=EMU_BL_STEP_CC?1:b->pending<=-EMU_BL_STEP_CC?-1:0;
 if(!d)return;
 b->pending-=d*EMU_BL_STEP_CC;
 int level=b->current+d;
 if(level<1)level=1;
 if(level>EMU_BL_MAX)level=EMU_BL_MAX;
 if(level==b->current){b->pending=0;return;}
 char path[4096];
 if(!bl_path(path,b->path,"brightness")||!bl_write_value(path,level,0)){b->enabled=false;return;}
 b->current=level;b->next=now+EMU_BL_STEP_MS;
 if(level==1||level==EMU_BL_MAX)b->pending=0;
}
#endif
