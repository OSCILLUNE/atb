/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_SPEAKER_ROUTE_H
#define EMUPLER_SPEAKER_ROUTE_H
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sound/asound.h>
#include <unistd.h>

/* Match the stock AC50 jack policy using documented ALSA controls.
 * Reference: mpc-sample-lab/docs/audio-display.en.md. No raw GPIO writes. */
#define SPEAKER_JOURNAL "/run/emupler-sd-qa/state/speaker-snapshot"
enum { ROUTE_SPEAKER,ROUTE_PHONES,ROUTE_LINE,ROUTE_MIC,ROUTE_COUNT };
typedef struct {
 int fd;
 struct snd_ctl_elem_id ids[ROUTE_COUNT];
 long original;
 bool changed, hybrid;
 const char *journal;
 int64_t next;
} SpeakerRoute;

static inline bool route_control(int fd,const char *name,bool writable,struct snd_ctl_elem_id *out){
 const unsigned int interfaces[]={SNDRV_CTL_ELEM_IFACE_MIXER,SNDRV_CTL_ELEM_IFACE_CARD};
 for(unsigned i=0;i<sizeof interfaces/sizeof interfaces[0];i++){
  struct snd_ctl_elem_info info={0};
  info.id.iface=interfaces[i];
  snprintf((char*)info.id.name,sizeof info.id.name,"%s",name);
  if(ioctl(fd,SNDRV_CTL_IOCTL_ELEM_INFO,&info)==0 &&
     info.type==SNDRV_CTL_ELEM_TYPE_BOOLEAN && info.count==1 &&
     (info.access&SNDRV_CTL_ELEM_ACCESS_READ) &&
     (!writable||(info.access&SNDRV_CTL_ELEM_ACCESS_WRITE))){*out=info.id;return true;}
 }
 return false;
}
static inline bool route_read(const SpeakerRoute *s,unsigned id,long *out){
 struct snd_ctl_elem_value v={.id=s->ids[id]};
 if(ioctl(s->fd,SNDRV_CTL_IOCTL_ELEM_READ,&v)<0)return false;
 long val=v.value.integer.value[0];
 if(val!=0&&val!=1)return false;
 *out=val;return true;
}
static inline bool route_write(const SpeakerRoute *s,long on){
 struct snd_ctl_elem_value v={.id=s->ids[ROUTE_SPEAKER]};
 v.value.integer.value[0]=on;
 return ioctl(s->fd,SNDRV_CTL_IOCTL_ELEM_WRITE,&v)>=0;
}
static inline void speaker_route_tick(SpeakerRoute *s,int64_t now){
 if(s->fd<0||now<s->next)return;
 s->next=now+125;
 long phones,line,mic,current;
 if(!route_read(s,ROUTE_PHONES,&phones)||!route_read(s,ROUTE_LINE,&line)||
    !route_read(s,ROUTE_MIC,&mic)||!route_read(s,ROUTE_SPEAKER,&current))return;
 long desired=!line && (!phones||s->hybrid) && (!mic||s->original);
 if(current!=desired&&route_write(s,desired))s->changed=true;
}
static inline void speaker_route_close(SpeakerRoute *s){
 if(s->fd<0)return;
 if((!s->changed||route_write(s,s->original))&&s->journal)(void)unlink(s->journal);
 (void)ioctl(s->fd,SNDRV_CTL_IOCTL_ELEM_UNLOCK,&s->ids[ROUTE_SPEAKER]);
 close(s->fd);
 *s=(SpeakerRoute){.fd=-1};
}
static inline bool speaker_route_attach(SpeakerRoute *s,unsigned card){
 static const char *names[]={"Builtin Speaker Switch","Headphones Jack","Line Out Jack","Builtin Microphone Switch"};
 char path[64];snprintf(path,sizeof path,"/dev/snd/controlC%u",card);
 int fd=open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return false;
 SpeakerRoute next={.fd=fd};
 for(unsigned i=0;i<ROUTE_COUNT;i++){
   if(!route_control(fd,names[i],i==ROUTE_SPEAKER,&next.ids[i])){close(fd);return false;}
 }
 if(ioctl(fd,SNDRV_CTL_IOCTL_ELEM_LOCK,&next.ids[ROUTE_SPEAKER])<0||
    !route_read(&next,ROUTE_SPEAKER,&next.original)){close(fd);return false;}
 *s=next;
 return true;
}
static inline void speaker_route_open(SpeakerRoute *s,unsigned card,bool hybrid,const char *journal){
 /* Persist in trusted session tmpfs before changing the mixer. A launcher
    can restore the next audio route even after a core crash or SIGKILL. */
 if(!journal||!speaker_route_attach(s,card))return;
 int fd=open(journal,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
 if(fd<0){speaker_route_close(s);return;}
 const char original=(char)('0'+s->original);
 bool ok=write(fd,&original,1)==1;
 if(close(fd)!=0)ok=false;
 if(!ok){(void)unlink(journal);speaker_route_close(s);return;}
 s->journal=journal;
 s->hybrid=hybrid;
 speaker_route_tick(s,0);
}
static inline bool speaker_route_restore(unsigned card,const char *journal){
 int fd=open(journal,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return errno==ENOENT;
 char bytes[2];
 ssize_t n=read(fd,bytes,sizeof bytes);
 close(fd);
 if(n!=1||(bytes[0]!='0'&&bytes[0]!='1'))return false;
 SpeakerRoute s={.fd=-1};
 if(!speaker_route_attach(&s,card))return false;
 long saved=bytes[0]-'0';
 bool ok=s.original==saved||route_write(&s,saved);
 speaker_route_close(&s);
 return ok&&(unlink(journal)==0||errno==ENOENT);
}
#endif
