/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_CINEMA_FILES_H
#define EMUPLER_CINEMA_FILES_H
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
enum { FILM_FRAME=320*180*2,FILM_MAX=9000,FILM_NAME=251 };
enum { MEDIA_NONE=0, MEDIA_RGB565=1, MEDIA_VIDEO=2, MEDIA_AUDIO=3 };

static inline int film_file(int dir,const char *name,off_t limit){
 int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 struct stat st;
 if(fd>=0&&(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>limit)){close(fd);return -1;}
 return fd;
}
/* Short reads and interrupted syscalls are normal; EOF is distinguishable
 * from a real I/O error. Callers requiring a complete frame check length. */
static inline ssize_t film_read_at(int fd,void *buf,size_t count,off_t offset){
 unsigned char *p=buf;
 size_t done=0;
 while(done<count){
  ssize_t n=pread(fd,p+done,count-done,offset+(off_t)done);
  if(n<0&&errno==EINTR)continue;
  if(n<0)return -1;
  if(!n)break;
  done+=(size_t)n;
 }
 return (ssize_t)done;
}
static inline int film_frames(int fd){
 struct stat st;
 if(fd<0||fstat(fd,&st)||!st.st_size||st.st_size%FILM_FRAME)return 0;
 return (int)(st.st_size/FILM_FRAME);
}
static inline int film_open(int fd,const char *name){
 size_t len=strlen(name);
 if(name[0]=='.'||len<=7||len>FILM_NAME||strcasecmp(name+len-7,".rgb565"))return -1;
 for(const unsigned char *p=(const unsigned char*)name;*p;p++)if(*p<32||*p==127||*p=='/')return -1;
 int video=film_file(fd,name,(off_t)FILM_MAX*FILM_FRAME);
 if(!film_frames(video)){if(video>=0)close(video);return -1;}
 return video;
}
static inline bool media_good_name(const char *name){
 size_t len=strlen(name);
 if(!name[0]||name[0]=='.'||len>FILM_NAME)return false;
 for(const unsigned char *p=(const unsigned char*)name;*p;p++)if(*p<32||*p==127||*p=='/')return false;
 return true;
}
static inline int media_ext_kind(const char *name){
 if(!media_good_name(name))return MEDIA_NONE;
 const char *dot=strrchr(name,'.');
 if(!dot||dot==name)return MEDIA_NONE;
 if(!strcasecmp(dot,".rgb565"))return MEDIA_RGB565;
 static const char *const vids[]={".mp4",".m4v",".mkv",".webm",".avi",".mov",".mpg",".mpeg",".ts"};
 for(unsigned i=0;i<sizeof vids/sizeof vids[0];i++)if(!strcasecmp(dot,vids[i]))return MEDIA_VIDEO;
 static const char *const auds[]={".mp3",".flac",".ogg",".opus",".m4a",".aac",".wav"};
 for(unsigned i=0;i<sizeof auds/sizeof auds[0];i++)if(!strcasecmp(dot,auds[i]))return MEDIA_AUDIO;
 return MEDIA_NONE;
}
static inline int media_open_fd(int dir,const char *name,int *kind_out){
 int kind=media_ext_kind(name);
 if(kind_out)*kind_out=kind;
 if(kind==MEDIA_NONE)return -1;
 if(kind==MEDIA_RGB565)return film_open(dir,name);
 return film_file(dir,name,(off_t)2147483647LL);
}
#endif
