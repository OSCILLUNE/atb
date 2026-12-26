/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <string.h>
__asm__(".pushsection .rodata\n.balign 4\nabout_pixels:\n.incbin \"about.bin\"\n.popsection");
extern const uint32_t about_pixels[];
static bool about_open;
static int about_last=-1;
static bool about_key(unsigned st,unsigned key,unsigned val,bool shift){
 if(about_open){
   if(st==144&&key==81&&val)about_open=false;
   return true;
 }
 if(st!=144||key!=12||!val||!shift)return false;
 about_open=true;about_last=-1;return true;
}
static void about_draw(uint32_t *dst,int stride,int f,bool full){
 if(full)for(int y=0;y<240;y++)memcpy(dst+y*stride,about_pixels+y*320,320*4);
 if(!full||f)for(int y=0;y<116;y++){
   int off=f?320*240+((f-1)*116+y)*120:(5+y)*320+20;
   memcpy(dst+(5+y)*stride+20,about_pixels+off,120*4);
 }
}
static inline void about_tick(int64_t now){
 int f=(now/170)%8;
 if(f==about_last)return;
 bool full=about_last<0;
 about_draw(hw_fb,hw_stride,f,full);
 if(full)hw_screen_flush(0,0,320,240);
 else hw_screen_flush(20,5,140,121);
 about_last=f;
}
