/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_MAIN_VOLUME_H
#define EMUPLER_MAIN_VOLUME_H
#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
/* AC50 stock startup request: sample the surface's absolute knobs.
 * Consume the init response before starting our normal MIDI dispatch. */
static inline int64_t emu_volume_millis(void){
 struct timespec t;
 if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;
 return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static inline short emu_volume_wait(int fd,short events,int64_t until){
 struct pollfd p={.fd=fd,.events=events};
 for(;;){
   int64_t now=emu_volume_millis();
   if(now<0||now>=until)return 0;
   int n=poll(&p,1,(int)(until-now));
   if(n<0&&errno==EINTR)continue;
   return n>0?p.revents:0;
 }
}
static inline int emu_main_volume_snapshot(int fd){
 const uint8_t request[]={0xf0,0x47,0x7f,0x5c,0x42,0,0,0xf7};
 const int64_t start=emu_volume_millis();
 if(fd<0||start<0)return -1;
 const int64_t until=start+100;
 for(size_t i=0;i<sizeof request;){
   if(!(emu_volume_wait(fd,POLLOUT,until)&POLLOUT))return -1;
   ssize_t n=write(fd,request+i,sizeof request-i);
   if(n>0)i+=(size_t)n;
   else if(n==0||!(errno==EAGAIN||errno==EINTR))return -1;
 }
 int volume=-1;
 int64_t drain=until;
 unsigned status=0,cc=0;bool pending=false,in_sysex=false;
 while(emu_volume_wait(fd,POLLIN,drain)&POLLIN){
   uint8_t buf[64];ssize_t n=read(fd,buf,sizeof buf);
   if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
   if(n<=0)break;
   for(ssize_t i=0;i<n;i++){
     unsigned b=buf[i];
     if(b>=0xf8)continue;
     if(b==0xf0){in_sysex=true;status=0;pending=false;continue;}
     if(b==0xf7){in_sysex=false;status=0;pending=false;continue;}
     if(in_sysex){if(!(b&128))continue;in_sysex=false;}
     if(b&128){status=b;pending=false;continue;}
     if(status!=0xb0)continue;
     if(!pending){cc=b;pending=true;continue;}
     pending=false;
     if(cc==19){
       volume=(int)b;int64_t now=emu_volume_millis();
       if(now>=0&&now+8<drain)drain=now+8;
     }
   }
 }
 return volume;
}
#endif
