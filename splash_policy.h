/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_SPLASH_POLICY_H
#define ATB_SPLASH_POLICY_H
enum splash_action { SPLASH_IGNORE, SPLASH_DISMISS, SPLASH_STOCK };
static inline enum splash_action splash_event(int status,int a,int b,int rows){
 if(!b)return SPLASH_IGNORE;
 if(status==0x90&&a==81)return SPLASH_STOCK;
 if((status==0xb0&&a==100)||(status==0x90&&(a==111||a==82||(a>=37&&a<37+rows))))return SPLASH_DISMISS;
 return SPLASH_IGNORE;
}
#endif
