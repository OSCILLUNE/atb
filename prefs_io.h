/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_PREFS_IO_H
#define ATB_PREFS_IO_H
#include "atb_ui.h"
#include "atb_atomic_io.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
static void prefs_load(const char*path,struct prefs*p){
 *p=atb_defaults();if(!path)return;
 int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return;
 struct stat st;char s[128];ssize_t n=-1;
 if(fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&st.st_size<(off_t)sizeof s)
  do{n=read(fd,s,sizeof(s)-1);}while(n<0&&errno==EINTR);
 close(fd);if(n>0&&!memchr(s,0,(size_t)n)){s[n]=0;(void)prefs_parse(s,p);}
}
static int prefs_save(const char*path,const struct prefs*p){
 if(!path||!prefs_valid(p))return -1;
 char line[64];int n=snprintf(line,sizeof line,"ATB1 %d %d %d %d\n",p->fixed,p->skin,p->lights,p->timeout);
 return n>0&&(size_t)n<sizeof line?atb_atomic_save(path,line,(size_t)n):-1;
}
#endif
