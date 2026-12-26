/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "atb_music.h"
#include "audio_pcm.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "vendor/minimp3.h"
static pthread_t worker;
static bool joinable;
static atomic_int status=MUSIC_OFF;
static atomic_bool halt;
static atomic_uint vol=48;
static const char*song;
static int64_t ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void wait_until(int64_t deadline){
#ifdef ATB_MUSIC_TEST
 (void)deadline;return;
#endif
 while(!atomic_load(&halt)&&ms()<deadline){
  struct timespec t={.tv_nsec=5000000L};
  nanosleep(&t,NULL);
 }
}
static void*play(void*unused){
 (void)unused;
 unsigned char*data=NULL;int opened=0,ok=0;
 int fd=open(song,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat st;
 if(fd<0)goto done;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<1024||st.st_size>1000000){close(fd);goto done;}
 size_t size=(size_t)st.st_size,got=0;
 data=malloc(size);if(!data){close(fd);goto done;}
 while(got<size&&!atomic_load(&halt)){ssize_t n=read(fd,data+got,size-got);if(n<0&&errno==EINTR)continue;if(n<=0)break;got+=(size_t)n;}
 close(fd);if(got!=size)goto done;
 mp3dec_t decoder;mp3dec_init(&decoder);
 int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME],stereo[MINIMP3_MAX_SAMPLES_PER_FRAME*2];
 uint64_t frames=0,loop_frames=0;size_t pos=0;int64_t begin=0;
 while(!atomic_load(&halt)){
  if(pos>=size){
   if(frames==loop_frames)goto done;
   loop_frames=frames;pos=0;mp3dec_init(&decoder);
  }
  mp3dec_frame_info_t inf={0};
  int count=mp3dec_decode_frame(&decoder,data+pos,(int)(size-pos),pcm,&inf);
  if(inf.frame_bytes<=0){pos=size;continue;}
  pos+=(size_t)inf.frame_bytes;
  if(count<=0)continue;
  if(inf.channels!=1||inf.hz!=44100)goto done;
  if(!opened){
   if(emu_audio_open(44100)!=0)goto done;
   opened=1;emu_audio_seed_volume(atomic_load(&vol));begin=ms();atomic_store(&status,MUSIC_PLAYING);
  }
  for(int i=0;i<count;i++)stereo[2*i]=stereo[2*i+1]=pcm[i];
  emu_audio_set_volume(atomic_load(&vol));emu_audio_route_tick(ms());
  emu_audio_batch(stereo,(size_t)count);frames+=(unsigned)count;
  /* Pace decoded material to hardware time; stay at most one frame ahead. */
  wait_until(begin+(int64_t)(1000*frames/44100));
 }
 if(opened&&frames>0)ok=1;
done:
 if(opened)emu_audio_close();
 free(data);
 atomic_store(&status,(ok||atomic_load(&halt))?MUSIC_OFF:MUSIC_ERROR);
 return NULL;
}
int atb_music_state(void){return atomic_load(&status);}
void atb_music_volume(unsigned value){atomic_store(&vol,value>127?127:value);}
void atb_music_stop(void){
 atomic_store(&halt,true);
 if(joinable){pthread_join(worker,NULL);joinable=false;}
 atomic_store(&status,MUSIC_OFF);
}
void atb_music_start(const char*path){
 if(atb_music_state()==MUSIC_STARTING||atb_music_state()==MUSIC_PLAYING)return;
 atb_music_stop();if(!path){atomic_store(&status,MUSIC_ERROR);return;}
 song=path;atomic_store(&halt,false);atomic_store(&status,MUSIC_STARTING);
 if(pthread_create(&worker,NULL,play,NULL)){atomic_store(&status,MUSIC_ERROR);return;}
 joinable=true;
}
