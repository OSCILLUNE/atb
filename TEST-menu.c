/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "menu.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char**argv){
 assert(argc>=3);struct menu m;
 assert(load_menu(argv[1],&m)==0);assert(m.count==5&&m.stock==4);
 for(int i=0;i<5;i++){int c=0;assert(midi_event(0x90,37+i,100,&m,&c)==i+1);}
 int c=0;assert(midi_event(0xb0,100,65,&m,&c)==0&&c==4);
 assert(midi_event(0x90,111,100,&m,&c)==5);
 assert(midi_event(0x90,81,100,&m,&c)==5);
 assert(midi_event(0x90,40,0,&m,&c)==0);
 assert(load_menu(argv[2],&m)<0);
 puts("Menu, PADs, DATA, STOP, release ignored, traversal gate PASS");return 0;
}
