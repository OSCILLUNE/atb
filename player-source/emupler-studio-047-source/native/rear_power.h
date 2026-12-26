/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Power-node handling adapted from OSCILLUNE's SampleTERM. */
#ifndef EMUPLER_REAR_POWER_H
#define EMUPLER_REAR_POWER_H
#include "theme_palette.h"
#include <linux/input.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
static int power_probe(int *grabbed) {
    *grabbed=0;
    for(unsigned i=0;i<64;i++) {
        char path[48],name[128]={0};unsigned char keys[(KEY_MAX+8)/8]={0};
        snprintf(path,sizeof path,"/dev/input/event%u",i);
        int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(fd<0)continue;
        if(ioctl(fd,EVIOCGNAME(sizeof name-1),name)>0 &&
           (strstr(name,"gpio-keys") || strstr(name,"pwrkey") || strstr(name,"pmic") || !strcmp(name,"Power Button")) &&
           ioctl(fd,EVIOCGBIT(EV_KEY,sizeof keys),keys)>0 && (keys[KEY_POWER/8]&(1u<<(KEY_POWER%8)))) {
            keys[KEY_POWER/8]&=(unsigned char)~(1u<<(KEY_POWER%8));
            unsigned char types[(EV_MAX+8)/8]={0};
            int dedicated=ioctl(fd,EVIOCGBIT(0,sizeof types),types)>0;
            for(unsigned k=0;k<sizeof keys;k++)if(keys[k])dedicated=0;
            for(unsigned k=0;k<=EV_MAX;k++)
                if(k!=EV_SYN && k!=EV_KEY && k!=EV_MSC && k!=EV_REP && (types[k/8]&(1u<<(k%8))))dedicated=0;
            if(dedicated && ioctl(fd,EVIOCGRAB,1)==0)*grabbed=1;
            return fd;
        }
        close(fd);
    }
    return -1;
}

typedef struct { int fd, menu, choose; bool held; int64_t pressed; } RearPower;
static void power_init(RearPower *p){
 int grabbed=0;
 *p=(RearPower){.fd=power_probe(&grabbed)};
 if(!grabbed&&p->fd>=0){close(p->fd);p->fd=-1;}
}
static void power_done(RearPower *p){if(p->fd>=0)close(p->fd);}
static bool power_event(RearPower *p,unsigned type,unsigned code,int value,int64_t now){
 if(type==EV_SYN&&code==SYN_DROPPED){p->held=false;return false;}
 if(type!=EV_KEY||code!=KEY_POWER)return false;
 if(value==1){if(!p->held){p->held=true;p->pressed=now;}return false;}
 if(value!=0)return false; /* ignore kernel repeat */
 bool changed=p->held&&now>=p->pressed&&now-p->pressed<=1000&&p->menu!=2;
 p->held=false;
 if(changed){p->menu=p->menu?0:1;p->choose=0;}
 return changed;
}
static int power_poll(RearPower *p,int64_t now){
 if(p->fd<0)return 0;
 struct input_event ev[16];
 ssize_t n=read(p->fd,ev,sizeof ev);
 if(n<0&&errno!=EAGAIN&&errno!=EINTR){power_done(p);p->fd=-1;p->held=false;}
 int changed=0;
 for(size_t i=0;n>0&&i<(size_t)n/sizeof *ev;i++)
   if(power_event(p,ev[i].type,ev[i].code,ev[i].value,now))changed=1;
 return changed;
}
/* Player returns reserved code to its parent AFTER resource cleanup. */
static int power_request(void){return 0;}
static void power_key(RearPower *p,unsigned status,unsigned cc,unsigned value){
 if(status==0xb0&&p->menu==1&&cc==100&&value){p->choose=value<=64;return;}
 if(status!=0x90||!value||p->menu==2)return;
 if(cc==81||cc==14){p->menu=0;return;}
 if(p->menu!=1)return;
 if(cc==111&&p->choose){p->menu=power_request()==0?2:3;return;}
 if(cc==111)p->menu=0;
 if(cc==54)p->choose=1;else if(cc==55)p->choose=0;
}
#include "pixel.h"

static void power_label(uint32_t *fb,int stride,int cx,int y,const char *label,int k,uint32_t ink){
 int x=cx-(int)strlen(label)*3*k;
 for(;*label;label++,x+=6*k){
  char a=*label;
  int i=a>='A'&&a<='Z'?a-'A':a>='0'&&a<='9'?26+a-'0':-1;
  for(int r=0;i>=0&&r<7;r++)for(int c=0;c<5;c++)if(glyphs[i][r]&(16>>c))
   for(int dy=0;dy<k;dy++)for(int dx=0;dx<k;dx++)fb[(y+r*k+dy)*stride+x+c*k+dx]=ink;
  if(a=='?'){
   const uint8_t q[]={14,17,1,2,4,0,4};
   for(int r=0;r<7;r++)for(int c=0;c<5;c++)if(q[r]&(16>>c))
    for(int dy=0;dy<k;dy++)for(int dx=0;dx<k;dx++)fb[(y+r*k+dy)*stride+x+c*k+dx]=ink;
  }
  if(a==':'){fb[(y+2*k)*stride+x+2*k]=ink;fb[(y+5*k)*stride+x+2*k]=ink;}
  if(a=='['||a==']')for(int r=0;r<7;r++)fb[(y+r*k)*stride+x+(a=='['?1:4)*k]=ink;
 }
}
static void power_text(uint32_t *fb,int stride,int y,const char *label,int k,uint32_t ink){
 power_label(fb,stride,160,y,label,k,ink);
}
enum { POWER_CARD_X0=20,POWER_CARD_X1=300,POWER_CARD_Y0=69,POWER_CARD_Y1=186,
       POWER_TEXT_X0=32,POWER_TEXT_X1=288,POWER_CHOICE_Y0=108,POWER_CHOICE_Y1=148 };
static void power_tile(uint32_t *fb,int stride,int x0,int x1,bool selected,bool destructive,const Skin *s){
 uint32_t accent=destructive?s->alt:s->accent;
 int cy=POWER_CHOICE_Y0+6;
 for(int y=POWER_CHOICE_Y0;y<POWER_CHOICE_Y1;y++)for(int x=x0;x<x1;x++)
   fb[y*stride+x]=selected?accent:y<POWER_CHOICE_Y0+2?accent:s->block;
 int center=(x0+x1)/2;
 power_label(fb,stride,center,cy,destructive?"YES":"NO",2,selected?s->bg:s->ink);
 power_label(fb,stride,center,cy+18,"DATA",1,selected?s->bg:s->muted);
}
static void power_paint_choice(uint32_t *fb,int stride,int choice,const Skin *s){
 power_tile(fb,stride,32,154,!choice,false,s);
 power_tile(fb,stride,166,288,!!choice,true,s);
}
static void power_paint(uint32_t *fb,int stride,int menu,int choice,const Skin *s){
 for(int y=POWER_CARD_Y0;y<POWER_CARD_Y1;y++)for(int x=POWER_CARD_X0;x<POWER_CARD_X1;x++){
   bool edge=y==POWER_CARD_Y0||y==POWER_CARD_Y1-1||x==POWER_CARD_X0||x==POWER_CARD_X1-1;
   fb[y*stride+x]=edge?s->block:y<103?s->block:y>=157?s->block:s->bg;
 }
 if(menu==2){power_text(fb,stride,113,"POWERING OFF",2,s->ink);return;}
 if(menu==3){power_text(fb,stride,101,"COULD NOT POWER OFF",2,s->alt);power_text(fb,stride,165,"STOP: BACK",1,s->ink);return;}
 power_text(fb,stride,79,"SHUT DOWN MPC?",2,s->accent);
 power_paint_choice(fb,stride,choice,s);
 power_text(fb,stride,165,"TURN DATA TO CHOOSE",1,s->muted);
 power_text(fb,stride,176,"PRESS DATA TO CONFIRM",1,s->ink);
}
#endif
