/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "splash_policy.h"
int main(void){
 assert(splash_event(0x90,81,1,5)==SPLASH_IGNORE);
 assert(splash_event(0x90,81,0,5)==SPLASH_IGNORE);
 assert(splash_event(0x80,81,100,5)==SPLASH_IGNORE);
 assert(splash_event(0x99,37,100,5)==SPLASH_DISMISS);
 assert(splash_event(0x99,82,100,5)==SPLASH_DISMISS);
 assert(splash_event(0x99,44,100,5)==SPLASH_IGNORE);
 assert(splash_event(0x99,44,100,8)==SPLASH_DISMISS);
 assert(splash_event(0x90,82,100,5)==SPLASH_DISMISS);
 assert(splash_event(0x90,111,100,5)==SPLASH_DISMISS);
 assert(splash_event(0xb0,100,65,5)==SPLASH_DISMISS);
 assert(splash_event(0xb0,100,0,5)==SPLASH_IGNORE);
 assert(splash_event(0xb0,101,65,5)==SPLASH_IGNORE);
 return 0;
}
