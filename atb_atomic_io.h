/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_ATOMIC_IO_H
#define ATB_ATOMIC_IO_H
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
/* Pin the parent directory for all subsequent file operations. */
static inline int atb_open_parent(const char*path,char leaf[PATH_MAX]){
 if(!path||!*path||strlen(path)>=PATH_MAX)return -1;
 char dir[PATH_MAX];const char*slash=strrchr(path,'/');
 if(!slash){strcpy(dir,".");strcpy(leaf,path);}
 else{
  size_t n=(size_t)(slash-path);if(n){memcpy(dir,path,n);dir[n]=0;}else strcpy(dir,"/");
  strcpy(leaf,slash+1);
 }
 if(!*leaf||!strcmp(leaf,".")||!strcmp(leaf,".."))return -1;
 return open(dir,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
}
static inline int atb_regular_at(int parent,const char*leaf){
 struct stat st;return fstatat(parent,leaf,&st,AT_SYMLINK_NOFOLLOW)==0&&S_ISREG(st.st_mode);
}
/* Exclusive same-directory temp name; never reopen or follow a pre-existing file. */
static inline int atb_temp_at(int parent,const char*prefix,char leaf[PATH_MAX],const char*data,size_t size){
 static unsigned seq=0;int fd=-1;
 for(unsigned i=0;i<256;i++){
  int n=snprintf(leaf,PATH_MAX,"%s.%ld.%u",prefix,(long)getpid(),++seq);
  if(n<0||n>=PATH_MAX){leaf[0]=0;return -1;}
  fd=openat(parent,leaf,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
  if(fd>=0)break;
  if(errno!=EEXIST){leaf[0]=0;return -1;}
 }
 if(fd<0){leaf[0]=0;return -1;}
 size_t pos=0;int ok=1;
 while(pos<size){
  ssize_t n=write(fd,data+pos,size-pos);
  if(n<0&&errno==EINTR)continue;
  if(n<=0){ok=0;break;}pos+=(size_t)n;
 }
 if(fsync(fd))ok=0;
 if(close(fd))ok=0;
 if(!ok){unlinkat(parent,leaf,0);leaf[0]=0;return -1;}
 return 0;
}
static inline int atb_atomic_save(const char*path,const char*data,size_t len){
 char leaf[PATH_MAX],tmp[PATH_MAX]={0};int fd=atb_open_parent(path,leaf);
 if(fd<0)return -1;
 struct stat st;int rc=-1;
 if(fstatat(fd,leaf,&st,AT_SYMLINK_NOFOLLOW)==0){if(!S_ISREG(st.st_mode))goto done;}
 else if(errno!=ENOENT)goto done;
 if(atb_temp_at(fd,".atb-save",tmp,data,len))goto done;
 if(renameat(fd,tmp,fd,leaf))goto done;
 tmp[0]=0;
 /* On failed directory sync, the file may be visible, but persistence is
  * uncertain; do not report the save as durable. */
 if(fsync(fd))goto done;
 rc=0;
done:
 if(tmp[0])unlinkat(fd,tmp,0);
 close(fd);return rc;
}
#endif
