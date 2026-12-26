/* SPDX-License-Identifier: GPL-3.0-or-later
 * Dedicated evdev discovery adapted from OSCILLUNE SampleTERM check_linux.h. */
#ifndef ATB_POWER_INPUT_H
#define ATB_POWER_INPUT_H
#include <stdbool.h>
enum { ATB_POWER_EXIT=65 };
struct atb_power_press {long down;bool held;};
static inline bool atb_power_event(struct atb_power_press*p,int value,long age){
 if(value==1){p->down=age;p->held=true;return false;}
 if(value==0){bool short_press=p->held&&age-p->down<=1000&&age>=p->down;p->held=false;return short_press;}
 return false;
}
static inline void atb_power_dropped(struct atb_power_press*p){p->held=false;}
#if !defined(ATB_RENDER_TEST)&&!defined(ATB_LOOP_TEST)
#include <linux/input.h>
/* Only take ownership of an input node dedicated to KEY_POWER.
 * The grab is released by close(), including on process termination.
 * If absent/busy, leave the original power behavior unchanged. */
static int atb_power_open(int *grabbed) {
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
            if(dedicated && ioctl(fd,EVIOCGRAB,1)==0){*grabbed=1;return fd;}
        }
        close(fd);
    }
    return -1;
}
#endif
#endif
