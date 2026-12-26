/* Decoding verification only: never opens audio device. */
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "vendor/minimp3.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
 FILE*f=fopen("sampleboot/antonio.mp3","rb");assert(f);
 assert(fseek(f,0,SEEK_END)==0);long size=ftell(f);assert(size>0&&size<1000000);rewind(f);
 unsigned char*p=malloc((size_t)size);assert(p&&fread(p,1,(size_t)size,f)==(size_t)size);fclose(f);
 mp3dec_t decoder;mp3dec_init(&decoder);int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
 long at=0,frames=0;
 while(at<size){mp3dec_frame_info_t inf={0};int n=mp3dec_decode_frame(&decoder,p+at,(int)(size-at),pcm,&inf);if(inf.frame_bytes<=0)break;at+=inf.frame_bytes;if(n){assert(inf.channels==1&&inf.hz==44100);frames+=n;}}
 free(p);assert(frames>60*44100&&frames<70*44100);
 printf("Existing song decode-only PASS: %ld bytes; mono 44100Hz; %.3f seconds\n",size,(double)frames/44100);return 0;
}
