/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "skins.h"
int main(void){
 int skin=0;
 int vals[ATB_SKINS]={0,32,64,96,127};
 for(int i=0;i<ATB_SKINS;i++){assert(atb_k3_event(0xb0,18,vals[i],&skin));assert(skin==i);}
 for(int i=ATB_SKINS-1;i>=0;i--){assert(atb_k3_event(0xb0,18,vals[i],&skin));assert(skin==i);}
 assert(atb_k3_event(0xb0,18,26,&skin)&&skin==0);
 assert(atb_k3_event(0xb0,18,28,&skin)&&skin==1);
 assert(atb_k3_event(0xb0,18,25,&skin)&&skin==1);
 assert(atb_k3_event(0xb0,18,23,&skin)&&skin==0);
 assert(atb_k3_event(0xb0,18,127,&skin)&&skin==4);
 assert(atb_k3_event(0xb0,18,0,&skin)&&skin==0);
 assert(!atb_k3_event(0xb0,100,65,&skin)&&skin==0);
 assert(!atb_k3_event(0x90,18,100,&skin)&&skin==0);
 assert(!atb_k3_event(0xb0,18,128,&skin)&&skin==0);
 assert(atb_skins[4].name!=0);
 return 0;
}
