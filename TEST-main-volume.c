/* MIDI snapshot parser exercise against a private socketpair, not hardware. */
#define _GNU_SOURCE
#include "main_volume.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/socket.h>
static void*reply(void*data){
 int fd=*(int*)data;unsigned char req[8];size_t pos=0;
 while(pos<sizeof req){ssize_t n=read(fd,req+pos,sizeof req-pos);assert(n>0);pos+=(size_t)n;}
 assert(req[0]==0xf0&&req[7]==0xf7);
 /* Short old SysEx reply ended by a channel status; valid volume follows. */
 const unsigned char message[]={0xf0,0x47,0x7f,0xf8,0xb0,19,77};
 assert(write(fd,message,sizeof message)==sizeof message);return NULL;
}
int main(void){
 int f[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,f));pthread_t t;assert(!pthread_create(&t,NULL,reply,&f[1]));
 assert(emu_main_volume_snapshot(f[0])==77);
 assert(!pthread_join(t,NULL));close(f[0]);close(f[1]);
 puts("MIDI volume snapshot: truncated SysEx followed by legal channel status/CC19 recovers PASS");
}
