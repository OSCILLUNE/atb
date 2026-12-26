/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "studio_wav.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
static uint16_t le16(const unsigned char *p){return (uint16_t)(p[0]|((unsigned)p[1]<<8));}
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void wr16(unsigned char *p,unsigned n){p[0]=(unsigned char)n;p[1]=(unsigned char)(n>>8);}
static void wr32(unsigned char *p,uint32_t n){for(int i=0;i<4;i++)p[i]=(unsigned char)(n>>(8*i));}
bool studio_pread(int fd,void *buf,size_t count,uint64_t offset){
 unsigned char *p=buf;
 while(count){
   ssize_t got=pread(fd,p,count,(off_t)offset);
   if(got<0&&errno==EINTR)continue;
   if(got<=0){if(!got)errno=EIO;return false;}
   p+=got;count-=(size_t)got;offset+=(uint64_t)got;
 }
 return true;
}
static bool wrall(int fd,const void *buf,size_t count){
 const unsigned char *p=buf;
 while(count){
   ssize_t sent=write(fd,p,count);
   if(sent<0&&errno==EINTR)continue;
   if(sent<=0){if(!sent)errno=EIO;return false;}
   p+=sent;count-=(size_t)sent;
 }
 return true;
}
bool studio_wav_name(const char *s){
 if(!s||s[0]=='.')return false;
 size_t n=strnlen(s,STUDIO_NAME+1);
 if(n<5||n>STUDIO_NAME||strcasecmp(s+n-4,".wav"))return false;
 for(size_t i=0;i<n;i++)if((unsigned char)s[i]<32||s[i]==127||s[i]=='/'||s[i]=='\\')return false;
 return true;
}
int studio_wav_open(int dir,const char *name,StudioWav *out,struct stat *identity){
 if(!studio_wav_name(name)){errno=EINVAL;return -1;}
 int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
 if(fd<0)return -1;
 struct stat st;unsigned char hdr[16];uint64_t limit;
 if(fstat(fd,&st)<0)goto io;
 if(!S_ISREG(st.st_mode)||st.st_size<44)goto bad;
 if(!studio_pread(fd,hdr,12,0))goto io;
 if(memcmp(hdr,"RIFF",4)||memcmp(hdr+8,"WAVE",4))goto bad;
 limit=(uint64_t)le32(hdr+4)+8;
 if(limit>(uint64_t)st.st_size||limit<44)goto bad;
 bool have_fmt=false,have_data=false;
 StudioWav w={0};uint32_t bytes=0;
 for(uint64_t pos=12, chunks=0;pos+8<=limit&&chunks<128;chunks++){
   if(!studio_pread(fd,hdr,8,pos))goto io;
   uint32_t n=le32(hdr+4);uint64_t start=pos+8,next=start+(uint64_t)n+(n&1);
   if(next>limit)goto bad;
   if(!memcmp(hdr,"fmt ",4)&&!have_fmt){
      if(n<16)goto bad;
      if(!studio_pread(fd,hdr,16,start))goto io;
      w.channels=le16(hdr+2);w.rate=le32(hdr+4);
      if(le16(hdr)!=1||(w.channels!=1&&w.channels!=2)||w.rate<8000||w.rate>192000||
         le16(hdr+14)!=16||le16(hdr+12)!=2*w.channels||le32(hdr+8)!=w.rate*w.channels*2)goto bad;
      have_fmt=true;
   }else if(!memcmp(hdr,"data",4)&&!have_data){
      w.data=start;bytes=n;have_data=true;
   }
   if(have_fmt&&have_data){
      if(!bytes||bytes%(w.channels*2))goto bad;
      w.frames=bytes/(w.channels*2);*out=w;if(identity)*identity=st;return fd;
   }
   pos=next;
 }
bad: errno=EINVAL;
io: {int e=errno;close(fd);errno=e;return -1;}
}
static bool identity_eq(const struct stat *a,const struct stat *b){
 return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&a->st_size==b->st_size&&
        a->st_mtime==b->st_mtime&&a->st_ctime==b->st_ctime;
}
bool studio_same_file(int dir,const char *name,const struct stat *identity){
 struct stat st;
 if(!studio_wav_name(name)){errno=EINVAL;return false;}
 if(fstatat(dir,name,&st,AT_SYMLINK_NOFOLLOW))return false;
 if(!S_ISREG(st.st_mode)||!identity_eq(&st,identity)){errno=ESTALE;return false;}
 return true;
}
static int publish(int dir,const char *tmp,const char *out){
#ifdef __linux__
 return (int)syscall(SYS_renameat2,dir,tmp,dir,out,1u); /* RENAME_NOREPLACE */
#elif defined(__APPLE__)
 return renameatx_np(dir,tmp,dir,out,RENAME_EXCL);
#else
 errno=ENOTSUP;return -1;
#endif
}
static int trim_do(int dir,const char *source,const struct stat *expected,
                    uint64_t from,uint64_t to,const atomic_bool *cancel,
                    char out[STUDIO_NAME+1],bool overwrite){
 StudioWav w;struct stat existing;
 int in=studio_wav_open(dir,source,&w,&existing);
 if(in<0)return -1;
 int dst=-1; char tmp[64]={0};int error=0;
 if(!identity_eq(&existing,expected)){error=ESTALE;goto done;}
 if(from>=to||to>w.frames||to-from>(UINT32_MAX-36)/(2*w.channels)){error=EINVAL;goto done;}
 uint64_t n=(to-from)*w.channels*2,offset=w.data+from*w.channels*2;
 struct statvfs space;
 if(fstatvfs(dir,&space)<0){error=errno;goto done;}
 uint64_t block=space.f_frsize?space.f_frsize:space.f_bsize;
 if(!block||space.f_bavail<(n+44+block-1)/block){error=ENOSPC;goto done;}
 for(unsigned i=0;i<32;i++){
   snprintf(tmp,sizeof tmp,".studio-trim-%ld-%u.tmp",(long)getpid(),i);
   dst=openat(dir,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
   if(dst>=0||errno!=EEXIST)break;
 }
 if(dst<0){error=errno;tmp[0]=0;goto done;}
 unsigned char hdr[44]={0},blockbuf[32768];
 memcpy(hdr,"RIFF",4);wr32(hdr+4,(uint32_t)n+36);memcpy(hdr+8,"WAVEfmt ",8);wr32(hdr+16,16);
 wr16(hdr+20,1);wr16(hdr+22,w.channels);wr32(hdr+24,w.rate);
 wr32(hdr+28,w.rate*w.channels*2);wr16(hdr+32,w.channels*2);wr16(hdr+34,16);
 memcpy(hdr+36,"data",4);wr32(hdr+40,(uint32_t)n);
 if(!wrall(dst,hdr,sizeof hdr)){error=errno;goto done;}
 while(n){
   if(cancel&&atomic_load_explicit(cancel,memory_order_relaxed)){error=ECANCELED;goto done;}
   size_t len=n<sizeof blockbuf?(size_t)n:sizeof blockbuf;
   if(!studio_pread(in,blockbuf,len,offset)||!wrall(dst,blockbuf,len)){error=errno;goto done;}
   offset+=len;n-=len;
 }
 if(fsync(dst)<0){error=errno;goto done;}
 if(close(dst)<0){error=errno;dst=-1;goto done;}dst=-1;
 if(!studio_same_file(dir,source,expected)){error=errno;goto done;}
 if(cancel&&atomic_load_explicit(cancel,memory_order_relaxed)){error=ECANCELED;goto done;}
 if(overwrite){
   if(renameat(dir,tmp,dir,source)){error=errno;goto done;}
   tmp[0]=0;snprintf(out,STUDIO_NAME+1,"%s",source);
   (void)fsync(dir); /* Some removable filesystems reject directory fsync. */
   goto done;
 }
 unsigned stem=(unsigned)strlen(source)-4;
 if(stem>STUDIO_NAME-14)stem=STUDIO_NAME-14;
 for(unsigned i=0;i<100;i++){
   if(i)snprintf(out,STUDIO_NAME+1,"%.*s-trim-%02u.wav",(int)stem,source,i);
   else snprintf(out,STUDIO_NAME+1,"%.*s-trim.wav",(int)stem,source);
   if(!publish(dir,tmp,out)){tmp[0]=0;(void)fsync(dir);goto done;}
   if(errno!=EEXIST){error=errno;goto done;}
 }
 error=EEXIST;
done:
 if(dst>=0)close(dst);
 if(tmp[0])unlinkat(dir,tmp,0);
 close(in);
 if(error){errno=error;return -1;}
 return 0;
}

int studio_wav_trim(int dir,const char *source,const struct stat *expected,
                    uint64_t from,uint64_t to,const atomic_bool *cancel,
                    char out[STUDIO_NAME+1]){
 return trim_do(dir,source,expected,from,to,cancel,out,false);
}
int studio_wav_trim_replace(int dir,const char *source,const struct stat *expected,
                            uint64_t from,uint64_t to,const atomic_bool *cancel,
                            char out[STUDIO_NAME+1]){
 return trim_do(dir,source,expected,from,to,cancel,out,true);
}
