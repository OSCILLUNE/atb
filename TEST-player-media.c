/* Synthetic filenames/contents only; no playback, decoder or hardware. */
#define _GNU_SOURCE
#include "player-source/emupler-studio-047-source/native/cinema_files.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
 char tmp[]="/tmp/atb-player-media.XXXXXX";assert(mkdtemp(tmp));assert(!chdir(tmp));
 assert(!mkdir("player",0700)&&!mkdir("cinema",0700));
 FILE*f=fopen("player/sample.mp3","w");assert(f);fputs("dummy",f);fclose(f);
 f=fopen("cinema/old.mp3","w");assert(f);fputs("dummy",f);fclose(f);
 assert(!symlink("../cinema/old.mp3","player/link.mp3"));
 assert(!mkdir("player/nested.mp3",0700));
 int dir=open("player",O_RDONLY|O_DIRECTORY|O_NOFOLLOW);assert(dir>=0);
 int kind=0,fd=media_open_fd(dir,"sample.mp3",&kind);assert(fd>=0&&kind==MEDIA_AUDIO);close(fd);
 assert(media_open_fd(dir,"link.mp3",&kind)<0);
 assert(media_open_fd(dir,"nested.mp3",&kind)<0);
 assert(media_open_fd(dir,"../cinema/old.mp3",&kind)<0);
 assert(media_open_fd(dir,".hidden.mp3",&kind)<0);
 assert(media_open_fd(dir,"https://outside/file.mp3",&kind)<0);
 assert(media_ext_kind("sample.MKV")==MEDIA_VIDEO&&media_ext_kind("mix.FLAC")==MEDIA_AUDIO);
 close(dir);puts("Standalone Player local media filename/type, no symlink/dir/traversal/network names PASS");
}
