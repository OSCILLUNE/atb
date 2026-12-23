/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "menu.h"
#include "hw.h"
#include "pixel.h"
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
#define SELECTOR_TITLE "SAMPLESELECT"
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
 }
}
static void paint(const struct menu*m,int sel){
 box(0,0,320,240,0x101419);
 text(14,12,2,SELECTOR_TITLE,0xffffff);
 box(14,34,292,2,0x43cb91);
 int step=m->count>6?20:27;
 for(int i=0;i<m->count;i++){
  int y=43+i*step;char num[2]={(char)('1'+i),0};
  box(12,y,296,step-3,sel==i?0x28684c:0x202830);
  text(19,y+3,2,num,sel==i?0xafffed:0x80969b);
  text(41,y+3,strlen(m->row[i].label)>22?1:2,m->row[i].label,0xf2f9f8);
 }
 text(13,220,1,"PADS OR DATA - BOOT     STOP - STOCK",0xb1c8cc);
 hw_screen_flush(0,0,320,240);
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
 hw_install_stop_signals(stop);int status=0,a=0,half=0,cursor=0,rc=0;paint(m,cursor);
 struct timespec begin,at;
 if(clock_gettime(CLOCK_MONOTONIC,&begin)<0){hw_screen_close();hw_midi_close(fd);return m->stock+1;}
 while(active&&!hw_screen_failed&&!rc){
  if(clock_gettime(CLOCK_MONOTONIC,&at)<0||at.tv_sec-begin.tv_sec>=60)break;
  struct pollfd p={fd,POLLIN,0};int ready=poll(&p,1,100);
  if(ready<0&&errno==EINTR)continue;
  if(ready<0||(p.revents&(POLLERR|POLLHUP|POLLNVAL)))break;
  if(!(p.revents&POLLIN))continue;
  unsigned char b[64];ssize_t n=read(fd,b,sizeof b);
  if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
  if(n<=0)break;
  for(ssize_t i=0;i<n&&!rc;i++){
   unsigned x=b[i];if(x>=0xf8)continue;
   if(x&128){status=x;half=0;continue;}
   if(status!=0x90&&status!=0x80&&status!=0xb0)continue;
   if(!half){a=x;half=1;continue;}
   half=0;int prev=cursor;rc=midi_event(status,a,x,m,&cursor);
   if(cursor!=prev)paint(m,cursor);
  }
 }
 hw_screen_close();hw_midi_close(fd);return rc?rc:m->stock+1;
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
