/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Direct ALSA playback. PCM constraints adapted from OSCILLUNE's SampleTERM. */
#define _GNU_SOURCE
#include "audio_pcm.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <time.h>
#include <sound/asound.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "speaker_route.h"

enum { RATE=44100, MAX_FRAMES=2048, RING_FRAMES=16384, BLOCK=256, PREFILL=1440, RECOVER_PREFILL=512, MAX_CHANNELS=4 };
static pthread_mutex_t audio_mu=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t audio_cv=PTHREAD_COND_INITIALIZER;
static pthread_t audio_thread;
static atomic_bool audio_stop;
static bool audio_thread_live;
static unsigned char ring[RING_FRAMES*MAX_CHANNELS*4];
static size_t read_at, in_ring;
static atomic_ulong pcm_frames, xruns, dropped;
static unsigned negotiated_buffer, negotiated_period, batch_prefill_ms;
static const char *diag_path, *diag_system;
static unsigned long diag_steps, diag_empty, diag_source, diag_previous_source;
static int64_t diag_last_audio_ms, diag_longest_gap_ms;
static int fd = -1;
static SpeakerRoute speaker={.fd=-1};
void emu_audio_route_tick(int64_t now){speaker_route_tick(&speaker,now);}
static union {int32_t pcm[MAX_FRAMES*MAX_CHANNELS]; float fp[MAX_FRAMES*MAX_CHANNELS];} queue;
static unsigned output_rate=RATE, output_float, output_channels=2;
static size_t queued;
static double phase, core_rate;
/* Safe start until the player turns MAIN VOLUME. Cap unity below original fixed gain. */
static float gain=.12f, target_gain=.12f;
#ifdef EMUPLER_TEST_VOLUME
static unsigned samples_since_set, observed_pos=128;
#endif
void emu_audio_set_volume(unsigned value){
    if(value>127)value=127;
    float position=(float)value/127.f;
    target_gain=.60f*position*position;
#ifdef EMUPLER_TEST_VOLUME
    observed_pos=value;
    samples_since_set=0;
#endif
}

void emu_audio_seed_volume(unsigned value){
    emu_audio_set_volume(value);gain=target_gain;
}

static int pcm_card(int *virtual_audio) {
    *virtual_audio=0;
    char link[128], line[256];
    int platform = -1;
    ssize_t n=readlink("/dev/snd/by-path/platform-sound",link,sizeof link-1);
    if(n>0&&n<(ssize_t)sizeof link-1){
        link[n]=0;
        const char *leaf=strrchr(link,'/');
        (void)sscanf(leaf?leaf+1:link,"controlC%d",&platform);
    }
    FILE *f=fopen("/proc/asound/pcm","r");
    if(!f)return -1;
    int analog=-1, loopback=-1, analog_count=0, loopback_count=0;
    while(fgets(line,sizeof line,f)){
        int c,d;
        if(!strcasestr(line,"playback")||sscanf(line,"%d-%d:",&c,&d)!=2||c<0||d)continue;
        if(strcasestr(line,"Loopback PCM")) {loopback=c;loopback_count++;continue;}
        char path[64],id[32]={0};
        snprintf(path,sizeof path,"/proc/asound/card%d/id",c);
        FILE *id_f=fopen(path,"r");
        if(id_f){(void)fgets(id,sizeof id,id_f);fclose(id_f);id[strcspn(id,"\r\n")]=0;}
        if(c==platform||!strcmp(id,"I2S")||strcasestr(line,"ak4558")){analog=c;analog_count++;}
    }
    fclose(f);
    if(analog_count==1)return analog;
    if(!analog_count&&loopback_count==1&&getenv("EMUPLER_QA_AUDIO")){*virtual_audio=1;return loopback;}
    return -1;
}
static void interval(struct snd_pcm_hw_params *p,unsigned id,unsigned low,unsigned high){
    p->intervals[id-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL]=(struct snd_interval){.min=low,.max=high,.integer=1};
}
static int setup(int handle,unsigned pmin,unsigned pmax,unsigned bmin,unsigned bmax){
    struct snd_pcm_hw_params hw={0};
    for(size_t i=0;i<sizeof(hw.intervals)/sizeof(hw.intervals[0]);i++)hw.intervals[i].max=UINT_MAX;
    for(size_t i=0;i<sizeof(hw.masks)/sizeof(hw.masks[0]);i++)memset(hw.masks[i].bits,0xff,sizeof hw.masks[i].bits);
    unsigned bits[]={SNDRV_PCM_ACCESS_RW_INTERLEAVED,output_float?SNDRV_PCM_FORMAT_FLOAT_LE:SNDRV_PCM_FORMAT_S32_LE,SNDRV_PCM_SUBFORMAT_STD};
    for(size_t i=0;i<sizeof(bits)/sizeof(bits[0]);i++){
        memset(hw.masks[i].bits,0,sizeof hw.masks[i].bits);
        hw.masks[i].bits[bits[i]/32]=1u<<(bits[i]%32);
    }
    hw.rmask=UINT_MAX;
    interval(&hw,SNDRV_PCM_HW_PARAM_RATE,output_rate,output_rate);
    interval(&hw,SNDRV_PCM_HW_PARAM_CHANNELS,output_channels,output_channels);
    interval(&hw,SNDRV_PCM_HW_PARAM_PERIOD_SIZE,pmin,pmax);
    interval(&hw,SNDRV_PCM_HW_PARAM_BUFFER_SIZE,bmin,bmax);
    if(ioctl(handle,SNDRV_PCM_IOCTL_HW_PARAMS,&hw)<0)return -1;
    snd_pcm_uframes_t buffer=hw.intervals[SNDRV_PCM_HW_PARAM_BUFFER_SIZE-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min;
    snd_pcm_uframes_t period=hw.intervals[SNDRV_PCM_HW_PARAM_PERIOD_SIZE-SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min;
    if(!period||buffer<=period)return -1;
    snd_pcm_uframes_t boundary=buffer;
    while(boundary<=LONG_MAX/2-buffer)boundary*=2;
    struct snd_pcm_sw_params sw={.period_step=1,.avail_min=period,.xfer_align=1,
        .start_threshold=buffer-period,.stop_threshold=buffer,.boundary=boundary};
    if(ioctl(handle,SNDRV_PCM_IOCTL_SW_PARAMS,&sw)<0)return -1;
    if(ioctl(handle,SNDRV_PCM_IOCTL_PREPARE)<0)return -1;
    negotiated_buffer=(unsigned)buffer;negotiated_period=(unsigned)period;
    return 0;
}
static void *pcm_worker(void *arg){
    (void)arg;
    unsigned char block[BLOCK*MAX_CHANNELS*4];
    const size_t stride=output_channels*4u;
    size_t cursor=0,count=0;
    const size_t batch_prefill=(size_t)output_rate*batch_prefill_ms/1000u;
    size_t prefill=batch_prefill?batch_prefill:PREFILL;
    const struct timespec short_pause={0,1000000};
    while(!atomic_load(&audio_stop)){
        if(cursor==count||(batch_prefill&&prefill)){
            pthread_mutex_lock(&audio_mu);
            while(in_ring<(prefill?prefill:1)&&!atomic_load(&audio_stop))
                pthread_cond_wait(&audio_cv,&audio_mu);
            if(atomic_load(&audio_stop)){pthread_mutex_unlock(&audio_mu);break;}
            prefill=0;
            if(cursor!=count){pthread_mutex_unlock(&audio_mu);continue;}
            count=in_ring<BLOCK?in_ring:BLOCK;
            size_t first=count<RING_FRAMES-read_at?count:RING_FRAMES-read_at;
            memcpy(block,ring+read_at*stride,first*stride);
            if(count>first)memcpy(block+first*stride,ring,(count-first)*stride);
            read_at=(read_at+count)%RING_FRAMES;
            in_ring-=count;cursor=0;
            pthread_mutex_unlock(&audio_mu);
        }
        struct snd_xferi x={.buf=block+cursor*stride,.frames=count-cursor};
        int r=ioctl(fd,SNDRV_PCM_IOCTL_WRITEI_FRAMES,&x);
        if(r>=0&&x.result>0&&(size_t)x.result<=count-cursor){
            cursor+=(size_t)x.result;
            atomic_fetch_add_explicit(&pcm_frames,(unsigned long)x.result,memory_order_relaxed);
            continue;
        }
        if((r<0&&errno==EPIPE)||x.result==-EPIPE){
            atomic_fetch_add_explicit(&xruns,1,memory_order_relaxed);
            if(ioctl(fd,SNDRV_PCM_IOCTL_PREPARE)==0){prefill=batch_prefill?batch_prefill:RECOVER_PREFILL;continue;}
        }
        nanosleep(&short_pause,NULL);
    }
    return NULL;
}
static int start_worker(int card,bool physical){
    if(fd<0)return -1;
    atomic_store(&audio_stop,false);
    int rc=pthread_create(&audio_thread,NULL,pcm_worker,NULL);
    if(rc){close(fd);fd=-1;errno=rc;return -1;}
    audio_thread_live=true;
    const char *journal=getenv("ATB_AUDIO_JOURNAL");
    if(physical&&journal&&!strncmp(journal,"/run/sampleboot.",16))
        speaker_route_open(&speaker,(unsigned)card,false,journal);
    return 0;
}
void emu_audio_diag_start(const char *path,const char *system){
    if(!path||path[0]!='/')return;
    diag_path=path;diag_system=system;
}
void emu_audio_diag_step(int64_t now_ms,int active){
    if(!diag_path)return;
    if(!active){
        diag_last_audio_ms=0;
        diag_previous_source=diag_source;
        return;
    }
    diag_steps++;
    if(diag_source==diag_previous_source){diag_empty++;return;}
    diag_previous_source=diag_source;
    if(diag_last_audio_ms&&now_ms-diag_last_audio_ms>diag_longest_gap_ms)
        diag_longest_gap_ms=now_ms-diag_last_audio_ms;
    diag_last_audio_ms=now_ms;
}
/* One atomic, bounded report at session end. Never write PCM or ROM paths. */
static void audio_diag_report(void){
    if(!diag_path)return;
    char tmp[PATH_MAX];
    int n=snprintf(tmp,sizeof tmp,"%s.tmp.XXXXXX",diag_path);
    if(n<0||(size_t)n>=sizeof tmp)return;
    int reportfd=mkstemp(tmp);
    if(reportfd<0)return;
    int nwrite=dprintf(reportfd,
       "schema=1\nsystem=%s\nchannels=%u\nspeaker_policy=%s\nsource_hz=%.0f\noutput_hz=%u\n"
       "pcm_period_frames=%u\npcm_buffer_frames=%u\npcm_written_frames=%lu\n"
       "alsa_xruns=%lu\nring_dropped_frames=%lu\ncore_steps=%lu\n"
       "steps_without_audio=%lu\nsource_frames=%lu\nlongest_audio_step_gap_ms=%lld\n",
       diag_system,fd>=0?output_channels:0,
       fd<0?"no_pcm":speaker.fd<0?"unavailable":speaker.hybrid?"hybrid":"mute_headphones",
       core_rate,fd>=0?output_rate:0,fd>=0?negotiated_period:0,fd>=0?negotiated_buffer:0,
       atomic_load_explicit(&pcm_frames,memory_order_relaxed),
       atomic_load_explicit(&xruns,memory_order_relaxed),
       atomic_load_explicit(&dropped,memory_order_relaxed),
       diag_steps,diag_empty,diag_source,(long long)diag_longest_gap_ms);
    const int close_rc=close(reportfd);
    if(nwrite>=0&&close_rc==0&&rename(tmp,diag_path)==0)return;
    (void)unlink(tmp);
}
void emu_audio_close(void){
    if(audio_thread_live){
        pthread_mutex_lock(&audio_mu);
        atomic_store(&audio_stop,true);
        pthread_cond_signal(&audio_cv);
        pthread_mutex_unlock(&audio_mu);
        pthread_join(audio_thread,NULL);
        audio_thread_live=false;
        if(getenv("EMUPLER_QA_AUDIO"))fprintf(stderr,"audio: channels=%u pcm_frames=%lu xruns=%lu dropped=%lu\n",output_channels,pcm_frames,xruns,dropped);
    }
    audio_diag_report();
    diag_path=NULL;
    if(fd>=0){(void)ioctl(fd,SNDRV_PCM_IOCTL_DROP);close(fd);fd=-1;}
    speaker_route_close(&speaker);
    queued=read_at=in_ring=0;phase=0;
    pcm_frames=xruns=dropped=0;
    diag_steps=diag_empty=diag_source=diag_previous_source=0;
    diag_last_audio_ms=diag_longest_gap_ms=0;
    negotiated_buffer=negotiated_period=0;
}
/* Only the explicit VM Loopback path uses the bridge's active format.
 * Real MPC output remains two-channel S32_LE at 44.1 kHz. */
static bool virtual_pcm_peer(int card,unsigned *period,unsigned *buffer){
    char path[80],line[128],format[24]={0};
    unsigned rate=0,channels=0,p=0,b=0;
    snprintf(path,sizeof path,"/proc/asound/card%d/pcm1c/sub0/hw_params",card);
    FILE *f=fopen(path,"r");if(!f)return false;
    while(fgets(line,sizeof line,f)){
       (void)sscanf(line,"format: %23s",format);
       (void)sscanf(line,"channels: %u",&channels);
       (void)sscanf(line,"rate: %u",&rate);
       (void)sscanf(line,"period_size: %u",&p);
       (void)sscanf(line,"buffer_size: %u",&b);
    }
    fclose(f);
    if((channels!=2&&channels!=4)||rate<32000||rate>96000||!p||b<=p||b>8192||
       (strcmp(format,"S32_LE")&&strcmp(format,"FLOAT_LE")))return false;
    output_channels=channels;output_rate=rate;output_float=!strcmp(format,"FLOAT_LE");
    *period=p;*buffer=b;return true;
}
int emu_audio_open(double input_rate){
    return emu_audio_open_buffered(input_rate,0);
}
int emu_audio_open_buffered(double input_rate,unsigned prefill_ms){
    emu_audio_close();
    batch_prefill_ms=prefill_ms<=100?prefill_ms:100;
    if(!(input_rate>=8000&&input_rate<=192000)){errno=EINVAL;return -1;}
    core_rate=input_rate;
    int virtual_audio=0,card=pcm_card(&virtual_audio);
    output_rate=virtual_audio?48000:44100;output_float=(unsigned)virtual_audio;
    if(card<0){errno=ENODEV;return -1;}
    char path[64];snprintf(path,sizeof path,"/dev/snd/pcmC%dD0p",card);
    output_channels=2;
    fd=open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return -1;
    if(virtual_audio){
        unsigned period=128,buffer=getenv("EMUPLER_QA_TINY_PCM")?384:2048;
        if(!getenv("EMUPLER_QA_TINY_PCM"))(void)virtual_pcm_peer(card,&period,&buffer);
        if(setup(fd,period,period,buffer,buffer)==0)return start_worker(card,false);
        emu_audio_close();return -1;
    }
    /* One frame of NES/GB audio is around 735 samples. Prefer enough kernel
       buffering for multiple frame-sized batches before the low-latency fallback. */
    const char *buf_env=getenv("EMUPLER_AUDIO_BUFFER");
    if(buf_env&&!strcmp(buf_env,"1")&&setup(fd,256,512,4096,4096)==0)
        return start_worker(card,!virtual_audio);
    if(buf_env&&!strcmp(buf_env,"1")){
        close(fd);
        fd=open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC);
        if(fd<0)return -1;
    }
    if(setup(fd,128,256,2048,2048)==0)return start_worker(card,!virtual_audio);
    close(fd);
    fd=open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return -1;
    if(setup(fd,128,512,1024,4096)==0)return start_worker(card,!virtual_audio);
    close(fd);
    fd=open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return -1;
    if(setup(fd,128,128,384,384)==0)return start_worker(card,!virtual_audio);
    emu_audio_close();return -1;
}
unsigned emu_audio_channels(void){return fd>=0?output_channels:0;}
int emu_audio_route_available(void){return speaker.fd>=0;}
int emu_audio_restore_route(void){
    const char *journal=getenv("ATB_AUDIO_JOURNAL");
    if(geteuid()!=0||!journal||strncmp(journal,"/run/sampleboot.",16))return 1;
    if(access(journal,F_OK)<0&&errno==ENOENT)return 0;
    int virtual_audio=0,card=pcm_card(&virtual_audio);
    return card>=0&&!virtual_audio&&speaker_route_restore((unsigned)card,journal)?0:1;
}
/* A PSP run can produce several VBlanks of audio. Give the worker
 * time to consume it before the next step. Never hold the queue lock
 * during a sleep. Bound the wait even if the PCM device stalls. */
void emu_audio_limit_lead(void){
    if(!audio_thread_live)return;
    const struct timespec tick={0,1000000};
    for(unsigned i=0;i<60&&!atomic_load(&audio_stop);i++){
        pthread_mutex_lock(&audio_mu);
        size_t queued_frames=in_ring;
        pthread_mutex_unlock(&audio_mu);
        if(queued_frames<=output_rate/16)break;
        if(nanosleep(&tick,NULL)<0)break;
    }
}
void emu_audio_flush(void){
    if(fd<0||!queued)return;
    const unsigned char *src=(const unsigned char*)&queue;
    pthread_mutex_lock(&audio_mu);
    size_t n=queued;
    if(n>RING_FRAMES-in_ring){
        size_t excess=n-(RING_FRAMES-in_ring);
        read_at=(read_at+excess)%RING_FRAMES;
        in_ring-=excess;atomic_fetch_add_explicit(&dropped,excess,memory_order_relaxed);
    }
    size_t write_at=(read_at+in_ring)%RING_FRAMES;
    size_t first=n<RING_FRAMES-write_at?n:RING_FRAMES-write_at;
    const size_t stride=output_channels*4u;
    memcpy(ring+write_at*stride,src,first*stride);
    if(n>first)memcpy(ring,src+first*stride,(n-first)*stride);
    in_ring+=n;
    pthread_cond_signal(&audio_cv);
    pthread_mutex_unlock(&audio_mu);
    queued=0;
}
static void audio_sample(int16_t left,int16_t right){
    if(fd<0)return;
    phase+=output_rate;
    while(phase>=core_rate){
        phase-=core_rate;
        if(queued==MAX_FRAMES)emu_audio_flush();
        if(queued==MAX_FRAMES)continue;
        /* Smooth knob moves across a few ms; zero ends in exact digital mute. */
        const float delta=target_gain-gain;
        if(delta<.00002f&&delta>-.00002f)gain=target_gain;
        else gain+=delta*.004f;
        const size_t off=queued*output_channels;
        for(unsigned c=2;c<output_channels;c++)queue.pcm[off+c]=0;
        if(output_float){
            const float scale=gain*(1.f/32768.f);
            queue.fp[off]=(float)left*scale;
            queue.fp[off+1]=(float)right*scale;
        }else{
            int32_t scale=(int32_t)(gain*65535.f);
            queue.pcm[off]=(int32_t)left*scale;
            queue.pcm[off+1]=(int32_t)right*scale;
        }
#ifdef EMUPLER_TEST_VOLUME
        if(++samples_since_set==8192)
            fprintf(stderr,"volume raw CC19=%u gain=%.4f target=%.4f\n",observed_pos,gain,target_gain);
#endif
        queued++;
    }
}
void emu_audio_sample(int16_t left,int16_t right){
    if(diag_path)diag_source++;
    audio_sample(left,right);
}
size_t emu_audio_batch(const int16_t *samples,size_t frames){
    if(diag_path)diag_source+=frames;
    if(fd<0)return frames;
    for(size_t i=0;i<frames;i++)audio_sample(samples[i*2],samples[i*2+1]);
    emu_audio_flush();return frames;
}
