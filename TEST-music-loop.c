/* Decoder/transport test against sink only, never opens hardware. */
#define _GNU_SOURCE
#include "atb_music.h"
#include "audio_pcm.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>
static atomic_uint opens,closes;
static atomic_ullong frames;
int emu_audio_open(double rate){assert(rate==44100);atomic_fetch_add(&opens,1);atomic_store(&frames,0);return 0;}
void emu_audio_close(void){atomic_fetch_add(&closes,1);}
void emu_audio_seed_volume(unsigned n){(void)n;}
void emu_audio_set_volume(unsigned n){(void)n;}
void emu_audio_route_tick(int64_t n){(void)n;}
size_t emu_audio_batch(const int16_t *p,size_t n){(void)p;atomic_fetch_add(&frames,n);return n;}
static void wait_frames(unsigned long long threshold){
 for(int i=0;i<5000&&atomic_load(&frames)<threshold;i++)usleep(1000);
 assert(atomic_load(&frames)>=threshold);
}
int main(void){
 atb_music_start("sampleboot/antonio.mp3");wait_frames(44100*70ULL); /* crosses original 65.646s */
 assert(atb_music_state()==MUSIC_PLAYING&&atomic_load(&opens)==1);
 atb_music_start("sampleboot/antonio.mp3");assert(atb_music_state()==MUSIC_PLAYING&&atomic_load(&opens)==1);
 atb_music_stop();assert(atb_music_state()==MUSIC_OFF&&atomic_load(&closes)==1);
 unsigned long long before=atomic_load(&frames);usleep(20000);assert(atomic_load(&frames)==before);
 atb_music_start("sampleboot/antonio.mp3");for(int i=0;i<5000&&atomic_load(&opens)<2;i++)usleep(1000);assert(atomic_load(&opens)==2);wait_frames(44100);atb_music_stop();assert(atomic_load(&closes)==2);
 puts("Existing music decode-only fake ALSA sink: loop beyond EOF, repeated PLAY idempotent, STOP joins/reset, restart opens new stream PASS");
}
