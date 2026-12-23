/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "menu.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char**argv){
 assert(argc>=3);struct menu m;
 assert(load_menu(argv[1],&m)==0);assert(m.count==5&&m.stock==4);
 static const unsigned char panel[][3]={
  {0x99,0x25,0x64},{0x99,0x24,0x64},{0x99,0x2a,0x64},{0x99,0x52,0x64},
  {0x99,0x28,0x64},{0x99,0x26,0x64},{0x99,0x2e,0x64},{0x99,0x2c,0x64}
 };
 for(int i=0;i<8;i++){int c=0;assert(midi_event(panel[i][0],panel[i][1],panel[i][2],&m,&c)==(i<5?i+1:0));}
 struct menu expanded=m; expanded.count=8;
 for(int i=0;i<8;i++){int c=0;assert(midi_event(panel[i][0],panel[i][1],panel[i][2],&expanded,&c)==i+1);}
 int c=0;assert(midi_event(0xb0,0x64,0x41,&m,&c)==0&&c==4);
 assert(midi_event(0xb0,0x64,0x01,&m,&c)==0&&c==0);
 assert(midi_event(0x90,0x6f,0x7f,&m,&c)==1);
 assert(midi_event(0x90,0x52,0x7f,&m,&c)==1);
 assert(midi_event(0x99,0x52,0x7f,&m,&c)==4);
 assert(midi_event(0x90,0x51,0x7f,&m,&c)==5);
 assert(midi_event(0x89,0x52,0x7f,&m,&c)==0);
 assert(midi_event(0x99,0x52,0x00,&m,&c)==0);
 assert(midi_event(0x90,0x25,0x7f,&m,&c)==0);
 assert(midi_event(0x99,0x51,0x7f,&m,&c)==0);
 assert(midi_event(0xb0,0x12,0x7f,&m,&c)==0&&c==0);
 assert(load_menu(argv[2],&m)<0);
 puts("Menu, PADs, DATA, STOP, release ignored, traversal gate PASS");return 0;
}
