/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "menu.h"
#include "hw.h"
#include "pixel.h"
#include "splash_policy.h"
#include "skins.h"
#include "version.h"
#include "transition.h"
#include "splash-art.inc"
#include <sound/asound.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#ifndef SELECTOR_TITLE
#define SELECTOR_TITLE "ANTONIO THE BOUNCER"
#endif
static volatile sig_atomic_t active=1;
static void stop(int s){(void)s;active=0;}
static void box(int x,int y,int w,int h,uint32_t c){
 if(!hw_fb)return;
 for(int j=y;j<y+h&&j<240;j++)for(int i=x;i<x+w&&i<320;i++)hw_fb[(size_t)j*hw_stride+i]=c;
}
static void text(int x,int y,int scale,const char*s,uint32_t c){
 for(;*s;s++,x+=6*scale){
  int i=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':-1;
  if(i>=0)for(int r=0;r<7;r++)for(int q=0;q<5;q++)if(glyphs[i][r]&(1<<(4-q)))box(x+q*scale,y+r*scale,scale,scale,c);
  if(*s=='-')box(x+scale,y+3*scale,3*scale,scale,c);
  if(*s=='.')box(x+2*scale,y+6*scale,scale,scale,c);
  if(*s==39)box(x+2*scale,y,scale,2*scale,c);
 }
}
/* Original compact lowercase forms for the Antonio splash lettering. */
static const uint8_t atb_lowercase[26][7]={
 {0,0,14,1,15,17,15},{16,16,30,17,17,17,30},{0,0,14,17,16,17,14},
 {1,1,15,17,17,17,15},{0,0,14,17,31,16,14},{6,9,8,28,8,8,8},
 {0,0,15,17,15,1,14},{16,16,30,17,17,17,17},{4,0,12,4,4,4,14},
 {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
 {0,0,26,21,21,21,21},{0,0,30,17,17,17,17},{0,0,14,17,17,17,14},
 {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
 {0,0,15,16,14,1,30},{8,8,28,8,8,9,6},{0,0,17,17,17,17,15},
 {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
 {0,0,17,17,15,1,14},{0,0,31,2,4,8,31}
};
static void splash_lettering(int x,int y,int scale,const char*s,uint32_t color,int stroke){
 for(;*s;s++,x+=6*scale){
  const uint8_t *g=*s>='a'&&*s<='z'?atb_lowercase[*s-'a']:*s>='A'&&*s<='Z'?glyphs[*s-'A']:NULL;
  if(g)for(int r=0;r<7;r++)for(int q=0;q<5;q++)if(g[r]&(1<<(4-q)))
   box(x+q*scale-stroke,y+r*scale-stroke,scale+2*stroke,scale+2*stroke,color);
 }
}
static void splash_title(int x,int y,int scale,const char*s){
 splash_lettering(x+2,y+2,scale,s,0x21746d,1);
 splash_lettering(x,y,scale,s,0x160e25,1);
 splash_lettering(x,y,scale,s,0xffecc9,0);
}
static void splash_paint(void){
 for(int y=0;y<240;y++)for(int x=0;x<320;x++){
  unsigned px=atb_splash_rgb565[y*320+x];
  unsigned r=px>>11,g=(px>>5)&63,b=px&31;
  hw_fb[(size_t)y*hw_stride+x]=(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|(b<<3)|(b>>2);
 }
 splash_title(17,24,3,"Antonio");
 splash_title(17,51,2,"The");
 splash_title(17,73,3,"Bouncer");
 box(17,103,39,2,0xd4a75d);
 box(57,103,17,2,0x53c6ae);
 splash_lettering(17,216,1,"OSCILLUNE",0x120f21,1);
 splash_lettering(17,216,1,"OSCILLUNE",0xf4ca82,0);
 hw_screen_flush(0,0,320,240);
}
static long elapsed_ms(struct timespec begin,struct timespec at){
 return (at.tv_sec-begin.tv_sec)*1000L+(at.tv_nsec-begin.tv_nsec)/1000000L;
}
static void paint(const struct menu*m,int sel,int index){
 const struct skin *c=&atb_skins[index];
 box(0,0,320,240,c->bg);
 text(14,9,2,SELECTOR_TITLE,c->ink);
 text(14,30,1,"K3 SKIN",c->muted);
 text(304-6*(int)strlen(c->name),30,1,c->name,c->accent);
 if(index==3){
  const uint32_t band[]={0xff9ecf,0xffd8ef,0xf9f2ff,0xd5a3f1,0x927add,0x394776};
  for(int i=0;i<6;i++)box(13+i*49,41,49,2,band[i]);
 }else box(13,41,294,2,c->accent);
 int step=m->count>6?20:27;
 for(int i=0;i<m->count;i++){
  int y=48+i*step;char num[2]={(char)('1'+i),0};
  box(12,y,296,step-3,sel==i?c->selected:c->normal);
  text(19,y+2,2,num,sel==i?c->hit:c->muted);
  text(41,y+2,strlen(m->row[i].label)>22?1:2,m->row[i].label,sel==i?c->hit:c->ink);
 }
 text(13,229,1,"PADS OR DATA - BOOT     STOP - STOCK",c->muted);
 text(307-6*(int)strlen(ATB_BUILD_VERSION),229,1,ATB_BUILD_VERSION,c->accent);
 hw_screen_flush(0,0,320,240);
}
static void farewell(int index,int accepted){
 const struct skin *c=&atb_skins[index];
 const char *line=accepted?"YOU'RE ON THE LIST.":"VIP NIGHT IS OVER.";
 box(0,0,320,240,c->bg);
 text((320-12*(int)strlen(line))/2,108,2,line,c->ink);
}
static int midi(void){
 FILE*f=fopen("/proc/asound/cards","r");if(!f)return -1;
 char line[256],p[48];int n,fd=-1;
 while(fgets(line,sizeof line,f))if(strstr(line,"Control Surface")&&sscanf(line,"%d",&n)==1){
  snprintf(p,sizeof p,"/dev/snd/midiC%dD0",n);
  fd=open(p,O_RDWR|O_NONBLOCK|O_CLOEXEC);break;
 }
 fclose(f);if(fd<0)return -1;
 for(int st=SNDRV_RAWMIDI_STREAM_OUTPUT;st<=SNDRV_RAWMIDI_STREAM_INPUT;st++){
  struct snd_rawmidi_params x={.stream=st,.buffer_size=4096,.avail_min=1,.mode=SNDRV_RAWMIDI_MODE_FRAMING_NONE};
  if(ioctl(fd,SNDRV_RAWMIDI_IOCTL_PARAMS,&x)<0){hw_midi_close(fd);return -1;}
 }
 return fd;
}
static int loop(const struct menu*m){
 int fd=midi();if(fd<0)return m->stock+1;
 if(hw_screen_open()<0){hw_midi_close(fd);return m->stock+1;}
 hw_install_stop_signals(stop);int status=0,a=0,half=0,cursor=0,rc=0,splash=1,skin=0;
 struct timespec begin,at;
 if(clock_gettime(CLOCK_MONOTONIC,&begin)<0){hw_screen_close();hw_midi_close(fd);return m->stock+1;}
 struct transition pending={0};
 splash_paint();
 while(active&&!hw_screen_failed&&!rc){
  if(clock_gettime(CLOCK_MONOTONIC,&at)<0)break;
  long age=elapsed_ms(begin,at);
  if(!pending.row&&age>=60000){rc=m->stock+1;break;}
  if(splash&&age>=1250){splash=0;paint(m,cursor,skin);}
  struct pollfd p={fd,POLLIN,0};
  int ready=poll(&p,1,pending.row?atb_transition_wait(&pending,age):splash?25:100);
  if(!active||hw_screen_failed)break;
  if(ready<0&&errno==EINTR)continue;
  if(ready<0||(p.revents&(POLLERR|POLLHUP|POLLNVAL)))break;
  if(p.revents&POLLIN){
   unsigned char b[64];ssize_t n=read(fd,b,sizeof b);
   if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
   if(n<=0)break;
   int splash_batch=splash;
   for(ssize_t i=0;i<n&&!rc&&active&&!hw_screen_failed;i++){
    unsigned x=b[i];if(x>=0xf8)continue;
    if(x&128){status=x;half=0;continue;}
    if(!atb_dispatch_status(status))continue;
    if(!half){a=x;half=1;continue;}
    half=0;
    if(pending.row){
     if(atb_transition_cancel(&pending,status,a,x))rc=m->stock+1;
     continue;
    }
    if(splash_batch){
     enum splash_action action=splash_event(status,a,x,m->count);
     if(action==SPLASH_STOCK)rc=m->stock+1;
     else if(action==SPLASH_DISMISS&&splash){splash=0;paint(m,cursor,skin);}
     continue;
    }
    int previous_skin=skin;
    if(atb_k3_event(status,a,x,&skin)){if(skin!=previous_skin)paint(m,cursor,skin);continue;}
    int prev=cursor,selected=midi_event(status,a,x,m,&cursor);
    if(cursor!=prev)paint(m,cursor,skin);
    if(selected==m->stock+1){rc=selected;continue;}
    if(selected){
     farewell(skin,1);
     hw_screen_flush(0,0,320,240);
     if(clock_gettime(CLOCK_MONOTONIC,&at)<0){rc=m->stock+1;continue;}
     atb_transition_arm(&pending,selected,elapsed_ms(begin,at));
    }
   }
  }
  /* Process queued input before committing a due choice: STOP wins the poll. */
  if(!rc&&pending.row&&active&&!hw_screen_failed){
   if(clock_gettime(CLOCK_MONOTONIC,&at)<0)break;
   rc=atb_transition_ready(&pending,elapsed_ms(begin,at));
  }
 }
 if(active&&!hw_screen_failed&&rc==m->stock+1){
  farewell(skin,0);
  hw_screen_flush(0,0,320,240);
 }
 hw_screen_close();hw_midi_close(fd);
 return active&&!hw_screen_failed&&rc?rc:m->stock+1;
}
int main(int argc,char**argv){
 struct menu m;if(argc==3&&!strcmp(argv[1],"--validate"))return load_menu(argv[2],&m)==0?0:64;
 if(argc==5&&!strcmp(argv[1],"--resolve")){
  char*end;long i=strtol(argv[3],&end,10);
  if(*end||i<1||i>MENU_MAX||load_menu(argv[2],&m)<0)return 64;
  return resolve_row(&m,(int)i-1,argv[4])==0?0:64;
 }
 if(argc!=2||load_menu(argv[1],&m)<0)return 64;
 return loop(&m);
}
