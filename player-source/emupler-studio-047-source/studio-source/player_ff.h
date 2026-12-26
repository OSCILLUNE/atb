/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_PLAYER_FF_H
#define EMUPLER_PLAYER_FF_H
#include "player_time.h"
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/mem.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

/* Native AC50 output is 44.1 kHz. Keep legacy raw RGB565 sidecars separate
 * (48 kHz), but convert decoded media once to this rate. */
enum { PLAYER_FF_RATE = 44100, PLAYER_PCM_CAP = PLAYER_FF_RATE*2,
       PLAYER_AVIO_BUFFER = 32768, PLAYER_VIDEO_MAX_W = 1920,
       PLAYER_VIDEO_MAX_PIXELS = 1920*1080, PLAYER_AUDIO_MAX_CHANNELS = 8,
       PLAYER_VIDEO_QUEUE_CAP = 256, PLAYER_VIDEO_QUEUE_BYTES = 8*1024*1024 };

typedef struct {
 AVFormatContext *fmt;
 AVIOContext *io;
 int media_fd;
 bool fd_owned;
 int64_t io_pos, io_size, io_deadline_ms;
 AVCodecContext *vdec, *adec;
 struct SwsContext *sws;
 struct SwrContext *swr;
 AVChannelLayout swr_layout;
 int swr_rate, swr_format;
 AVFrame *vf, *af, *last_vf;
 AVPacket *pkt;
 AVPacket *video_queue[PLAYER_VIDEO_QUEUE_CAP];
 unsigned video_q_head,video_q_count;
 size_t video_q_bytes;
 int vstream, astream;
 bool has_video, has_audio, eof, seeking, io_error, duration_known;
 bool frame_ready, frame_dirty, origin_known;
 bool pkt_pending, video_pending, audio_pending, demux_eof;
 bool video_flushed, audio_flushed, video_done, audio_done, audio_drained;
 bool trim_audio, audio_from_start, audio_observed, audio_frame_time_known;
 bool seek_tail_proven;
 int64_t seek_tail_ms, audio_observed_end_us, audio_frame_start_us;
 int64_t duration_ms, frame_pts_ms, pending_video_ms, next_video_ms;
 int64_t origin_us, seek_target_ms, audio_end_ms, video_end_ms;
 uint64_t pcm_frames_produced;
 int src_w, src_h, out_w, out_h, off_x, off_y;
 int audio_rate, audio_ch;
 unsigned mode;
 char info[48];
 uint16_t video_rgb[320 * 240];
 int16_t pcm_ring[PLAYER_PCM_CAP * 2];
 size_t pcm_head, pcm_count;
 int16_t swr_tmp[PLAYER_PCM_CAP * 2];
} PlayerMedia;

static inline int64_t player_ff_pcm_position(int64_t pos){
 if(pos<0)pos=0;
 if(pos>PLAYER_MAX_DURATION_MS)pos=PLAYER_MAX_DURATION_MS;
 return pos*PLAYER_FF_RATE/1000;
}

/* Bound compressed video buffering, not decoded frames. Defer only a
 * pending video packet, in demux order, to refill PCM behind a coarsely
 * interleaved local video chunk. Include retained buffers and side data
 * in the byte budget; the packet-count cap bounds allocation overhead. */
static size_t player_ff_packet_bytes(const AVPacket *p){
 size_t n=p->buf?p->buf->size:(p->size>0?(size_t)p->size:0);
 if(n>PLAYER_VIDEO_QUEUE_BYTES)return PLAYER_VIDEO_QUEUE_BYTES+1u;
 for(int i=0;i<p->side_data_elems;i++){
    if(p->side_data[i].size>PLAYER_VIDEO_QUEUE_BYTES-n)return PLAYER_VIDEO_QUEUE_BYTES+1u;
    n+=p->side_data[i].size;
 }
 return n;
}
static void player_ff_video_queue_clear(PlayerMedia *m){
 for(unsigned i=0;i<PLAYER_VIDEO_QUEUE_CAP;i++)if(m->video_queue[i])av_packet_free(&m->video_queue[i]);
 m->video_q_head=m->video_q_count=0;m->video_q_bytes=0;
}
static bool player_ff_defer_video(PlayerMedia *m){
 if(!m->pkt_pending||!m->pkt||m->pkt->stream_index!=m->vstream||
    m->video_q_count>=PLAYER_VIDEO_QUEUE_CAP)return false;
 size_t n=player_ff_packet_bytes(m->pkt);
 if(n>PLAYER_VIDEO_QUEUE_BYTES-m->video_q_bytes)return false;
 AVPacket *q=av_packet_alloc();
 if(!q)return false; /* preserve packet and backpressure on OOM */
 av_packet_move_ref(q,m->pkt);
 unsigned tail=(m->video_q_head+m->video_q_count)%PLAYER_VIDEO_QUEUE_CAP;
 m->video_queue[tail]=q;m->video_q_count++;m->video_q_bytes+=n;
 m->pkt_pending=false;return true;
}
static int player_ff_send_queued_video(PlayerMedia *m){
 AVPacket **q=&m->video_queue[m->video_q_head];
 int rc=avcodec_send_packet(m->vdec,*q);
 if(rc<0)return rc;
 m->video_q_bytes-=player_ff_packet_bytes(*q);
 av_packet_free(q);m->video_q_head=(m->video_q_head+1)%PLAYER_VIDEO_QUEUE_CAP;
 m->video_q_count--;return 0;
}
static void player_ff_close(PlayerMedia *m){
 if(!m)return;
 if(m->sws)sws_freeContext(m->sws);
 if(m->swr)swr_free(&m->swr);
 av_channel_layout_uninit(&m->swr_layout);
 if(m->vf)av_frame_free(&m->vf);
 if(m->af)av_frame_free(&m->af);
 if(m->last_vf)av_frame_free(&m->last_vf);
 if(m->pkt)av_packet_free(&m->pkt);
 player_ff_video_queue_clear(m);
 if(m->vdec)avcodec_free_context(&m->vdec);
 if(m->adec)avcodec_free_context(&m->adec);
 if(m->fmt)avformat_close_input(&m->fmt);
 /* CUSTOM_IO is caller-owned; the demuxer may replace its allocated buffer. */
 if(m->io){av_freep(&m->io->buffer);avio_context_free(&m->io);}
 if(m->fd_owned)close(m->media_fd);
 memset(m,0,sizeof *m);
 m->media_fd=m->vstream=m->astream=-1;
}

static void player_ff_scale_frame_from(PlayerMedia *m,AVFrame *src);
static void player_ff_set_mode(PlayerMedia *m,unsigned mode){
 m->mode=mode%3;
 if(!m->has_video||m->src_w<=0||m->src_h<=0)return;
 int box_w=320, box_h=m->mode==0?180:240, top_y=m->mode==0?20:0;
 if(m->mode==2){
    m->out_w=box_w;m->out_h=box_h;m->off_x=0;m->off_y=0;
 }else{
    int64_t w=(int64_t)m->src_w*box_h/m->src_h;
    int64_t h=box_h;
    if(w>box_w){w=box_w;h=(int64_t)m->src_h*box_w/m->src_w;}
    m->out_w=(int)(w&~1);if(m->out_w<2)m->out_w=2;
    m->out_h=(int)h;if(m->out_h<2)m->out_h=2;
    m->off_x=(box_w-m->out_w)/2;
    m->off_y=top_y+(box_h-m->out_h)/2;
 }
 memset(m->video_rgb,0,sizeof m->video_rgb);
 if(m->frame_ready&&m->last_vf&&m->last_vf->width>0)player_ff_scale_frame_from(m,m->last_vf);
}

/* No path is passed to the demuxer. All input is from a duplicate of the
 * already opened, validated regular file; secondary media opens are denied. */
static int player_ff_interrupt(void *opaque){
 PlayerMedia *m=opaque;
 return !active||(m->io_deadline_ms&&now_ms()>=m->io_deadline_ms);
}
static int player_ff_read(void *opaque,uint8_t *buf,int size){
 PlayerMedia *m=opaque;
 if(player_ff_interrupt(m))return AVERROR_EXIT;
 if(size<=0)return AVERROR(EINVAL);
 if(m->io_pos>=m->io_size)return AVERROR_EOF;
 if(size>m->io_size-m->io_pos)size=(int)(m->io_size-m->io_pos);
 ssize_t n;
 do{n=pread(m->media_fd,buf,(size_t)size,(off_t)m->io_pos);}
 while(n<0&&errno==EINTR&&!player_ff_interrupt(m));
 if(n<0)return AVERROR(errno);
 if(!n)return AVERROR(EIO); /* file shortened after validation */
 m->io_pos+=n;
 return (int)n;
}
static int64_t player_ff_io_seek(void *opaque,int64_t offset,int whence){
 PlayerMedia *m=opaque;
 if(whence==AVSEEK_SIZE)return m->io_size;
 whence&=~AVSEEK_FORCE;
 int64_t base=whence==SEEK_SET?0:whence==SEEK_CUR?m->io_pos:whence==SEEK_END?m->io_size:-1;
 if(base<0||offset< -base||offset>m->io_size-base)return AVERROR(EINVAL);
 m->io_pos=base+offset;
 return m->io_pos;
}
static int player_ff_no_secondary(AVFormatContext *s,AVIOContext **pb,const char *url,
                                  int flags,AVDictionary **options){
 (void)s;(void)pb;(void)url;(void)flags;(void)options;
 return AVERROR(EACCES);
}
static bool player_ff_video_size(int w,int h){
 return w>0&&h>0&&w<=PLAYER_VIDEO_MAX_W&&h<=PLAYER_VIDEO_MAX_W&&
        (int64_t)w*h<=PLAYER_VIDEO_MAX_PIXELS;
}
static bool player_ff_audio_format(int rate,int channels,int format){
 return rate>=4000&&rate<=384000&&channels>0&&channels<=PLAYER_AUDIO_MAX_CHANNELS&&
        format>=0&&format<AV_SAMPLE_FMT_NB&&av_get_bytes_per_sample(format)>0;
}
/* Stream-info probing may open decoders before the playback ones. Apply
 * the same single-threaded, bounded-pixel policy to known probe streams. */
static int player_ff_stream_info(AVFormatContext *fmt){
 unsigned count=fmt->nb_streams;
 if(count>32)return AVERROR(EINVAL);
 AVDictionary **options=count?av_calloc(count,sizeof *options):NULL;
 if(count&&!options)return AVERROR(ENOMEM);
 int rc=0;
 for(unsigned i=0;i<count;i++){
    if(av_dict_set(&options[i],"threads","1",0)<0||
       (fmt->streams[i]->codecpar->codec_type==AVMEDIA_TYPE_VIDEO&&
        av_dict_set(&options[i],"max_pixels","2359296",0)<0)){rc=AVERROR(ENOMEM);break;}
 }
 if(!rc)rc=avformat_find_stream_info(fmt,options);
 for(unsigned i=0;i<count;i++)av_dict_free(&options[i]);
 av_free(options);
 return rc;
}
static bool player_ff_open(PlayerMedia *m,int fd,unsigned mode){
 memset(m,0,sizeof *m);
 m->media_fd=m->vstream=m->astream=-1;
 m->audio_from_start=true;
 AVDictionary *opts=NULL;
 struct stat st;
 if(fd<0||fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>INT32_MAX)goto fail;
 m->media_fd=fcntl(fd,F_DUPFD_CLOEXEC,0);
 if(m->media_fd<0)goto fail;
 m->fd_owned=true;m->io_size=st.st_size;
 uint8_t *buffer=av_malloc(PLAYER_AVIO_BUFFER);if(!buffer)goto fail;
 m->io=avio_alloc_context(buffer,PLAYER_AVIO_BUFFER,0,m,player_ff_read,NULL,player_ff_io_seek);
 if(!m->io){av_free(buffer);goto fail;}
 m->io->seekable=AVIO_SEEKABLE_NORMAL;
 av_log_set_level(AV_LOG_QUIET);
 m->fmt=avformat_alloc_context();if(!m->fmt)goto fail;
 m->fmt->pb=m->io;m->fmt->flags|=AVFMT_FLAG_CUSTOM_IO;
 m->fmt->io_open=player_ff_no_secondary;
 m->fmt->interrupt_callback=(AVIOInterruptCB){player_ff_interrupt,m};
 m->fmt->probesize=2*1024*1024;m->fmt->max_analyze_duration=4*AV_TIME_BASE;m->fmt->max_streams=32;
 /* Only standalone audio/video containers corresponding to the library's
  * extensions. No playlist, reference or network inputs. */
 if(av_dict_set(&opts,"format_whitelist","mov,mp4,m4a,matroska,webm,avi,mpeg,mpegts,mp3,flac,ogg,aac,wav",0)<0||
    av_dict_set(&opts,"enable_drefs","0",0)<0||
    av_dict_set(&opts,"use_absolute_path","0",0)<0)goto fail;
 m->io_deadline_ms=now_ms()+10000;
 if(avformat_open_input(&m->fmt,NULL,NULL,&opts)<0)goto fail;
 av_dict_free(&opts);
 if(player_ff_stream_info(m->fmt)<0)goto fail;
 m->io_deadline_ms=0;
 for(unsigned i=0;i<m->fmt->nb_streams;i++){
    AVStream *st=m->fmt->streams[i];
    if(st->codecpar->codec_type==AVMEDIA_TYPE_VIDEO&&m->vstream<0&&
       !(st->disposition&AV_DISPOSITION_ATTACHED_PIC))
       m->vstream=(int)i;
    else if(st->codecpar->codec_type==AVMEDIA_TYPE_AUDIO&&m->astream<0)
       m->astream=(int)i;
 }
 if(m->vstream>=0){
    AVCodecParameters *par=m->fmt->streams[m->vstream]->codecpar;
    const AVCodec *c=avcodec_find_decoder(par->codec_id);
    /* 320x240 display: decoding 4K offers no visual benefit and can exceed
     * the bounded Player address space. Allow 1080p/portrait, one decoder
     * thread; slightly larger decoder max_pixels allows coded alignment. */
    if(c&&player_ff_video_size(par->width,par->height)&&(m->vdec=avcodec_alloc_context3(c))&&
       avcodec_parameters_to_context(m->vdec,par)>=0){
       m->vdec->thread_count=1;m->vdec->max_pixels=2048LL*1152;
       if(avcodec_open2(m->vdec,c,NULL)>=0){
          m->has_video=true;m->src_w=par->width;m->src_h=par->height;
       }
    }
    /* Reject unsupported/high-resource videos rather than silently play
     * their audio while the requested video is missing. */
    if(!m->has_video)goto fail;
 }
 if(m->astream>=0){
    AVCodecParameters *par=m->fmt->streams[m->astream]->codecpar;
    const AVCodec *c=avcodec_find_decoder(par->codec_id);
    if(c&&(m->adec=avcodec_alloc_context3(c))&&
       avcodec_parameters_to_context(m->adec,par)>=0){
       m->adec->thread_count=1;
       if(avcodec_open2(m->adec,c,NULL)>=0){
          m->has_audio=true;m->audio_rate=par->sample_rate;m->audio_ch=m->adec->ch_layout.nb_channels;
       }
    }
    if(!m->has_audio){
       if(m->adec)avcodec_free_context(&m->adec);
       m->astream=-1;
    }
 }
 if(!m->has_video&&!m->has_audio)goto fail;
 m->vf=av_frame_alloc();m->af=av_frame_alloc();m->last_vf=av_frame_alloc();m->pkt=av_packet_alloc();
 if(!m->vf||!m->af||!m->last_vf||!m->pkt)goto fail;
 if(m->fmt->duration>0&&m->fmt->duration!=AV_NOPTS_VALUE){
    m->duration_ms=m->fmt->duration/1000+(m->fmt->duration%1000!=0);
    if(!player_duration_valid(m->duration_ms))goto fail;
    m->duration_known=true;
 }
 /* Prefer the container timeline. Some demuxers only report stream
  * starts; preserve the relative A/V start offsets when either is known. */
 int64_t origin=m->fmt->start_time;
 if(origin==AV_NOPTS_VALUE){
   int ids[2]={m->vstream,m->astream};
   for(unsigned i=0;i<2;i++)if(ids[i]>=0){
     AVStream *s=m->fmt->streams[ids[i]];
     if(s->start_time!=AV_NOPTS_VALUE){
       int64_t t=av_rescale_q(s->start_time,s->time_base,AV_TIME_BASE_Q);
       if(origin==AV_NOPTS_VALUE||t<origin)origin=t;
     }
   }
 }
 if(origin!=AV_NOPTS_VALUE){m->origin_known=true;m->origin_us=origin;}
 if(m->has_video){
    const char *vc=avcodec_get_name(m->vdec->codec_id);
    snprintf(m->info,sizeof m->info,"%s %dX%d",vc,m->src_w,m->src_h);
 }else{
    const char *ac=avcodec_get_name(m->adec->codec_id);
    snprintf(m->info,sizeof m->info,"%s %d HZ %s",ac,m->audio_rate,m->audio_ch==1?"MONO":"STEREO");
 }
 player_ff_set_mode(m,mode);
 return true;
fail:
 av_dict_free(&opts);
 player_ff_close(m);
 return false;
}

/* Return false only for missing or unrepresentable timestamps. */
static bool player_ff_timestamp_us(PlayerMedia *m,AVFrame *frame,int stream,int64_t *rel_us){
 int64_t pts=frame->best_effort_timestamp;
 if(pts==AV_NOPTS_VALUE)pts=frame->pts;
 if(pts==AV_NOPTS_VALUE)return false;
 int64_t us=av_rescale_q(pts,m->fmt->streams[stream]->time_base,AV_TIME_BASE_Q);
 if(us==AV_NOPTS_VALUE)return false;
 if(!m->origin_known){m->origin_known=true;m->origin_us=us;}
 if((m->origin_us<0&&us>INT64_MAX+m->origin_us)||
    (m->origin_us>0&&us<INT64_MIN+m->origin_us))return false;
 int64_t rel=us-m->origin_us;
 if(rel < -PLAYER_MAX_DURATION_MS*1000 || rel > PLAYER_MAX_DURATION_MS*1000){
    m->io_error=true;return false;
 }
 *rel_us=rel;return true;
}
static bool player_ff_timestamp(PlayerMedia *m,AVFrame *frame,int stream,int64_t *ms){
 int64_t us;
 if(!player_ff_timestamp_us(m,frame,stream,&us))return false;
 *ms=us/1000;return true;
}
static int64_t player_ff_frame_step(PlayerMedia *m){
 AVRational fps=m->fmt->streams[m->vstream]->avg_frame_rate;
 if(fps.num<=0||fps.den<=0)return 33;
 int64_t step=av_rescale_q(1,av_inv_q(fps),(AVRational){1,1000});
 return step<1?1:step>1000?1000:step;
}

static void player_ff_push_pcm(PlayerMedia *m,const int16_t *src,int frames){
 if(frames<0||(size_t)frames>PLAYER_PCM_CAP-m->pcm_count){m->io_error=true;return;}
 for(int i=0;i<frames;i++){
    size_t tail=(m->pcm_head+m->pcm_count)%PLAYER_PCM_CAP;
    m->pcm_ring[tail*2]=src[i*2];
    m->pcm_ring[tail*2+1]=src[i*2+1];
    m->pcm_count++;
 }
 m->pcm_frames_produced+=(unsigned)frames;
 if(m->pcm_frames_produced>(uint64_t)player_ff_pcm_position(PLAYER_MAX_DURATION_MS)){m->io_error=true;return;}
 m->audio_end_ms=m->seek_target_ms+(int64_t)(m->pcm_frames_produced*1000/PLAYER_FF_RATE);
 if(m->audio_end_ms>PLAYER_MAX_DURATION_MS)m->io_error=true;
}

static void player_ff_scale_frame_from(PlayerMedia *m,AVFrame *src){
 if(!m->has_video||!src||!player_ff_video_size(src->width,src->height))return;
 m->sws=sws_getCachedContext(m->sws,src->width,src->height,(enum AVPixelFormat)src->format,
                             m->out_w,m->out_h,AV_PIX_FMT_RGB565LE,SWS_FAST_BILINEAR,NULL,NULL,NULL);
 if(!m->sws){m->io_error=true;return;}
 uint8_t *dst_planes[4]={(uint8_t*)(m->video_rgb+m->off_y*320+m->off_x),NULL,NULL,NULL};
 int dst_stride[4]={320*2,0,0,0};
 if(sws_scale(m->sws,(const uint8_t *const *)src->data,src->linesize,0,src->height,dst_planes,dst_stride)<=0){
    m->io_error=true;return;
 }
 m->frame_dirty=true;
}

/* Resampler format follows decoded frames, not a possibly stale codecpar.
 * Flush a previous format before reconfiguring and never overwrite a full
 * output queue. Return 1 for progress, 0 for backpressure, -1 for error. */
static int player_ff_drain_swr(PlayerMedia *m){
 if(!m->swr)return 0;
 int cap=(int)(PLAYER_PCM_CAP-m->pcm_count);
 if(cap<=0)return 0;
 if(cap>16384)cap=16384;
 uint8_t *out=(uint8_t*)m->swr_tmp;
 int n=swr_convert(m->swr,&out,cap,NULL,0);
 if(n<0)return -1;
 if(n)player_ff_push_pcm(m,m->swr_tmp,n);
 return n;
}
/* Observe every newly decoded audio frame exactly once, including preroll
 * discarded by trim. A from-start traversal with missing timestamps uses
 * sequential sample durations; an index seek may not claim that proof.
 * Track microseconds to avoid cumulative whole-ms truncation at 44.1 kHz. */
static bool player_ff_observe_audio(PlayerMedia *m,AVFrame *f){
 int rate=f->sample_rate>0?f->sample_rate:m->adec->sample_rate;
 if(rate<4000||rate>384000||f->nb_samples<=0||f->nb_samples>65536)return false;
 int64_t start=0;
 bool known=player_ff_timestamp_us(m,f,m->astream,&start);
 if(m->io_error)return false;
 if(!known&&m->audio_from_start){start=m->audio_observed_end_us;known=true;}
 m->audio_frame_time_known=known;m->audio_frame_start_us=start;
 if(known){
    int64_t span=av_rescale_q(f->nb_samples,(AVRational){1,rate},AV_TIME_BASE_Q);
    if(span<=0||start>PLAYER_MAX_DURATION_MS*1000-span)return false;
    int64_t end=start+span;
    if(end>m->audio_observed_end_us)m->audio_observed_end_us=end;
    m->audio_observed=true;
 }
 return true;
}
static int player_ff_audio_frame(PlayerMedia *m){
 AVFrame *f=m->af;
 int ch=f->ch_layout.nb_channels,rate=f->sample_rate,format=f->format;
 if(rate<=0)rate=m->adec->sample_rate;
 if(!player_ff_audio_format(rate,ch,format)||f->nb_samples<=0||f->nb_samples>65536||
    !f->extended_data)return -1;
 AVChannelLayout in={0};
 if(av_channel_layout_check(&f->ch_layout)&&f->ch_layout.order!=AV_CHANNEL_ORDER_UNSPEC){
    if(av_channel_layout_copy(&in,&f->ch_layout)<0)return -1;
 }else av_channel_layout_default(&in,ch);
 int result=-1;
 bool change=!m->swr||m->swr_rate!=rate||m->swr_format!=format||
             av_channel_layout_compare(&in,&m->swr_layout)!=0;
 if(change&&m->swr){
    if(m->pcm_count==PLAYER_PCM_CAP){result=0;goto done;}
    int drained=player_ff_drain_swr(m);
    if(drained<0)goto done;
    if(drained>0){result=0;goto done;}
    swr_free(&m->swr);av_channel_layout_uninit(&m->swr_layout);
 }
 if(!m->swr){
    AVChannelLayout out=AV_CHANNEL_LAYOUT_STEREO;
    if(av_channel_layout_copy(&m->swr_layout,&in)<0||
       swr_alloc_set_opts2(&m->swr,&out,AV_SAMPLE_FMT_S16,PLAYER_FF_RATE,
                          &in,format,rate,0,NULL)<0||
       swr_init(m->swr)<0)goto done;
    m->swr_rate=rate;m->swr_format=format;
    if(!m->has_video)
       snprintf(m->info,sizeof m->info,"%s %d HZ %s",avcodec_get_name(m->adec->codec_id),
                rate,ch==1?"MONO":"STEREO");
 }
 /* Drop precise input preroll after a backward seek; no stale samples
  * from the preceding keyframe should enter the playback ring. */
 int trim=0;
 if(m->trim_audio){
    int64_t target_us=m->seek_target_ms*1000;
    if(m->audio_frame_time_known&&m->audio_frame_start_us<target_us){
       int64_t skip=av_rescale_rnd(target_us-m->audio_frame_start_us,rate,1000000,AV_ROUND_UP);
       if(skip>=f->nb_samples){result=1;goto done;}
       trim=(int)skip;
    }
    if(m->io_error)goto done;
 }
 int count=f->nb_samples-trim;
 int upper=swr_get_out_samples(m->swr,count);
 if(upper<0||upper>PLAYER_PCM_CAP)goto done;
 if((size_t)upper>PLAYER_PCM_CAP-m->pcm_count){result=0;goto done;}
 const uint8_t *input[PLAYER_AUDIO_MAX_CHANNELS]={0};
 int planes=av_sample_fmt_is_planar(format)?ch:1;
 int stride=av_get_bytes_per_sample(format)*(planes==1?ch:1);
 for(int i=0;i<planes;i++){
    if(!f->extended_data[i])goto done;
    input[i]=f->extended_data[i]+(size_t)trim*stride;
 }
 uint8_t *out=(uint8_t*)m->swr_tmp;
 int n=swr_convert(m->swr,&out,upper,input,count);
 if(n<0)goto done;
 player_ff_push_pcm(m,m->swr_tmp,n);
 m->trim_audio=false;result=1;
done:
 av_channel_layout_uninit(&in);
 return result;
}

static int player_ff_audio_step(PlayerMedia *m){
 if(!m->adec||m->audio_done)return 0;
 if(!m->audio_pending){
    int r=avcodec_receive_frame(m->adec,m->af);
    if(r==AVERROR(EAGAIN))return 0;
    if(r==AVERROR_EOF){m->audio_done=true;return 1;}
    if(r<0||!player_ff_observe_audio(m,m->af))return -1;
    m->audio_pending=true;
 }
 int r=player_ff_audio_frame(m);
 if(r>0){av_frame_unref(m->af);m->audio_pending=false;}
 return r;
}
static int player_ff_video_step(PlayerMedia *m,int64_t target,bool *changed){
 if(!m->vdec||m->video_done)return 0;
 if(!m->video_pending){
    int r=avcodec_receive_frame(m->vdec,m->vf);
    if(r==AVERROR(EAGAIN))return 0;
    if(r==AVERROR_EOF){m->video_done=true;return 1;}
    if(r<0||!player_ff_video_size(m->vf->width,m->vf->height))return -1;
    int64_t pts_ms=m->next_video_ms;
    (void)player_ff_timestamp(m,m->vf,m->vstream,&pts_ms);
    if(m->io_error)return -1;
    m->pending_video_ms=pts_ms;
    m->next_video_ms=pts_ms+player_ff_frame_step(m);
    m->video_pending=true;
 }
 /* Keep a single future frame, not an already-decoded future image
  * and not a discarded decoder packet. Present the newest due frame. */
 if(m->pending_video_ms>target+20)return 0;
 av_frame_unref(m->last_vf);
 av_frame_move_ref(m->last_vf,m->vf);
 m->frame_pts_ms=m->pending_video_ms;
 m->video_end_ms=m->frame_pts_ms+player_ff_frame_step(m);
 m->frame_ready=true;m->video_pending=false;*changed=true;
 return 1;
}

static void player_ff_pump(PlayerMedia *m,int64_t target_ms){
 unsigned guard=0;bool changed=false;
 if(target_ms<0)target_ms=0;
 if(target_ms>PLAYER_MAX_DURATION_MS){m->io_error=true;return;}
 m->io_deadline_ms=now_ms()+1500;
 while(active&&!m->eof&&!m->io_error&&guard++<(m->video_q_count?384u:120u)&&now_ms()<m->io_deadline_ms){
    bool need_audio=m->has_audio&&m->pcm_count<8192;
    bool need_video=m->has_video&&(!m->frame_ready||m->frame_pts_ms<target_ms);
    if(m->video_pending&&m->pending_video_ms>target_ms+20)need_video=false;
    if(!need_audio&&!need_video&&!m->demux_eof)break;
    int a=player_ff_audio_step(m),v=player_ff_video_step(m,target_ms,&changed);
    if(a<0||v<0){m->io_error=true;break;}
    if(a||v)continue;
    if(m->video_q_count){
       int r=player_ff_send_queued_video(m);
       if(r==0)continue;
       if(r!=AVERROR(EAGAIN)){m->io_error=true;break;}
       /* A future frame prevents draining video now; continue to refill
        * audio, bounded by the compressed queue. Old video packets must
        * enter the decoder before newly demuxed video. */
    }
    if(m->pkt_pending){
       bool video=m->pkt->stream_index==m->vstream;
       if(video&&m->video_q_count){
          if(need_audio&&player_ff_defer_video(m))continue;
          break;
       }
       AVCodecContext *c=video?m->vdec:m->adec;
       int r=avcodec_send_packet(c,m->pkt);
       /* EAGAIN keeps packet ownership. When PCM needs refill, move the
        * blocked video packet to the bounded FIFO; never discard it. If
        * the queue reaches its limit, naturally resume as video advances. */
       if(r==AVERROR(EAGAIN)){
          if(video&&need_audio&&player_ff_defer_video(m))continue;
          break;
       }
       if(r<0){m->io_error=true;break;}
       av_packet_unref(m->pkt);m->pkt_pending=false;continue;
    }
    if(m->demux_eof){
       if(m->vdec&&!m->video_flushed&&!m->video_q_count){
          int r=avcodec_send_packet(m->vdec,NULL);
          if(r==0||r==AVERROR_EOF){m->video_flushed=true;if(r==AVERROR_EOF)m->video_done=true;continue;}
          if(r!=AVERROR(EAGAIN)){m->io_error=true;break;}
       }
       if(m->adec&&!m->audio_flushed){
          int r=avcodec_send_packet(m->adec,NULL);
          if(r==0||r==AVERROR_EOF){m->audio_flushed=true;if(r==AVERROR_EOF)m->audio_done=true;continue;}
          if(r!=AVERROR(EAGAIN)){m->io_error=true;break;}
       }
       if(m->has_audio&&m->audio_done&&!m->audio_drained){
          if(m->pcm_count==PLAYER_PCM_CAP)break;
          int n=player_ff_drain_swr(m);
          if(n<0){m->io_error=true;break;}
          if(n)continue;
          m->audio_drained=true;
       }
       if((!m->has_video||m->video_done)&&(!m->has_audio||m->audio_drained))m->eof=true;
       break;
    }
    int r=av_read_frame(m->fmt,m->pkt);
    if(r==AVERROR_EOF){m->demux_eof=true;continue;}
    if(r==AVERROR(EAGAIN))break;
    if(r<0){m->io_error=true;break;}
    if((m->pkt->stream_index==m->vstream&&m->vdec)||
       (m->pkt->stream_index==m->astream&&m->adec))m->pkt_pending=true;
    else av_packet_unref(m->pkt);
 }
 if(changed){
    if(m->last_vf->width!=m->src_w||m->last_vf->height!=m->src_h){
       m->src_w=m->last_vf->width;m->src_h=m->last_vf->height;
       player_ff_set_mode(m,m->mode);
    }else player_ff_scale_frame_from(m,m->last_vf);
 }
 m->io_deadline_ms=0;m->seeking=false;
}

static size_t player_ff_pop_pcm(PlayerMedia *m,int16_t *dst,size_t max_frames,
                                int16_t (*vis)[2],unsigned vis_n){
 size_t n=m->pcm_count<max_frames?m->pcm_count:max_frames;
 for(size_t i=0;i<n;i++){
    int16_t l=m->pcm_ring[m->pcm_head*2], r=m->pcm_ring[m->pcm_head*2+1];
    dst[i*2]=l;dst[i*2+1]=r;
    m->pcm_head=(m->pcm_head+1)%PLAYER_PCM_CAP;
    m->pcm_count--;
 }
 if(vis&&vis_n&&n){
    if(n>=vis_n){
       memcpy(vis,dst+(n-vis_n)*2,vis_n*sizeof vis[0]);
    }else{
       memmove(vis,vis+n,(vis_n-n)*sizeof vis[0]);
       memcpy(vis+(vis_n-n),dst,n*sizeof vis[0]);
    }
 }
 return n;
}

/* A demuxer seek return value alone is not proof of a playable access
 * point. MPEG-TS in particular may land on inter frames for a long GOP,
 * then return no decoded video at all. Validate the newly primed state. */
static bool player_ff_prime_seek(PlayerMedia *m,int64_t target_ms,bool from_start){
 int64_t deadline=now_ms()+2000;
 for(unsigned i=0;i<32&&active&&!m->io_error&&now_ms()<deadline;i++){
    player_ff_pump(m,target_ms);
    if(m->io_error)return false;
    bool video_ready=!m->has_video||
       (m->frame_ready&&(m->eof||m->video_pending||
                         m->frame_pts_ms>=target_ms-player_ff_frame_step(m)))||
       /* A video legitimately starting after the container timeline origin
        * can be pending during a rewind. Do not retain obsolete pixels. */
       (target_ms==0&&m->video_pending);
    /* Interleaving may defer the first audio packet behind a future video
     * frame. In A/V mode validate the picture now and trim audio when it
     * becomes available; audio-only needs actual PCM before reporting ready.
     * Sole exception: a from-start reopen that drained to EOF with no PCM
     * proves the stream really ends before the target (declared duration
     * can exceed the actual PCM), so the seek lands at end-of-stream
     * instead of falsely reporting failure. An index seek landing on EOF
     * alone is not that proof and still fails. */
    bool audio_ready=m->has_video||!m->has_audio||m->pcm_count>0;
    if(!audio_ready&&!m->has_video&&from_start&&m->audio_from_start&&
       m->eof&&m->audio_drained&&m->audio_observed&&
       m->audio_observed_end_us>0&&!m->pcm_frames_produced){
       int64_t actual=(m->audio_observed_end_us+999)/1000;
       if(actual<=target_ms+1&&player_duration_valid(actual)){
          m->seek_tail_proven=true;m->seek_tail_ms=actual;
          m->audio_end_ms=actual;audio_ready=true;
       }
    }
    if(video_ready&&audio_ready)return true;
    if(m->eof)return false;
 }
 return false;
}

static void player_ff_reset_decode(PlayerMedia *m,int64_t target_ms){
 m->io_error=false;
 if(m->vdec)avcodec_flush_buffers(m->vdec);
 if(m->adec)avcodec_flush_buffers(m->adec);
 if(m->swr)swr_free(&m->swr);
 av_channel_layout_uninit(&m->swr_layout);
 av_packet_unref(m->pkt);player_ff_video_queue_clear(m);av_frame_unref(m->vf);av_frame_unref(m->af);
 av_frame_unref(m->last_vf);
 m->pcm_head=m->pcm_count=0;
 m->eof=m->demux_eof=m->pkt_pending=m->video_pending=m->audio_pending=false;
 m->video_flushed=m->audio_flushed=m->video_done=m->audio_done=m->audio_drained=false;
 m->frame_ready=false;m->frame_dirty=m->has_video;m->seeking=true;
 /* A failed access-point probe must not display the previous clip time's
  * image. A successful one will replace this with its newly decoded frame. */
 memset(m->video_rgb,0,sizeof m->video_rgb);
 m->frame_pts_ms=m->pending_video_ms=0;
 m->trim_audio=true;m->seek_target_ms=target_ms;
 m->audio_from_start=m->audio_observed=m->audio_frame_time_known=false;
 m->audio_observed_end_us=m->audio_frame_start_us=0;
 m->seek_tail_proven=false;m->seek_tail_ms=0;
 m->pcm_frames_produced=0;m->audio_end_ms=m->video_end_ms=target_ms;
 m->next_video_ms=target_ms;
}

/* Reopen exclusively the same validated descriptor. This obtains the
 * actual first random-access packet, even when a container's own seek to
 * start-time incorrectly skips it. Release old decoders before probing,
 * keeping the Player address-space budget unchanged. */
static bool player_ff_reopen_seek(PlayerMedia *m,int64_t target_ms){
 if(!m->fd_owned)return false;
 int fd=fcntl(m->media_fd,F_DUPFD_CLOEXEC,0);
 if(fd<0)return false;
 unsigned mode=m->mode;
 player_ff_close(m);
 bool ok=player_ff_open(m,fd,mode);
 close(fd);
 if(!ok){m->io_error=true;return false;}
 player_ff_reset_decode(m,target_ms);
 m->audio_from_start=true;
 /* Reopening begins at zero, even though seek preroll targets a later
  * position. Missing timestamp frame fallback starts at the file origin. */
 m->next_video_ms=0;
 return player_ff_prime_seek(m,target_ms,true);
}

static bool player_ff_index_seek(PlayerMedia *m,int64_t access_ms,int64_t target_ms){
 int64_t t=access_ms*1000;
 if(m->origin_known){
    if(m->origin_us>INT64_MAX-t)return false;
    t+=m->origin_us;
 }
 m->io_deadline_ms=now_ms()+5000;
 int result=av_seek_frame(m->fmt,-1,t,AVSEEK_FLAG_BACKWARD);
 m->io_deadline_ms=0;
 if(result<0)return false;
 player_ff_reset_decode(m,target_ms);
 m->next_video_ms=access_ms;
 return player_ff_prime_seek(m,target_ms,false);
}

static bool player_ff_seek(PlayerMedia *m,int64_t target_ms){
 if(!m)return false;
 m->seek_tail_proven=false;m->seek_tail_ms=0;
 if(!m->fmt||!m->fd_owned)return false;
 if(target_ms<0)target_ms=0;
 if(m->duration_known&&target_ms>=m->duration_ms)
    target_ms=m->duration_ms>100?m->duration_ms-100:0;
 if(target_ms>PLAYER_MAX_DURATION_MS)return false;
 bool ts=m->has_video&&!strcmp(m->fmt->iformat->name,"mpegts");
 /* Rewind must be a true restart. For short TS offsets, decode from the
  * first keyframe rather than trusting its sparse timestamp seek. For
  * later TS offsets try a bounded lookback so the decoder can acquire a
  * keyframe before the requested frame. Long-GOP misses report a failed
  * seek instead of claiming playback/EOF at a stale image. */
 if(!target_ms||(ts&&target_ms<=10000))return player_ff_reopen_seek(m,target_ms);
 int64_t access=ts?target_ms-5000:target_ms;
 if(player_ff_index_seek(m,access,target_ms))return true;
 if(!active)return false;
 if(ts&&target_ms>15000&&player_ff_index_seek(m,target_ms-15000,target_ms))return true;
 /* Audio-only has no video access-point problem but can still land past
  * the real end when the declared duration overstates the PCM; only a
  * bounded from-start reopen can prove that (see prime_seek). */
 if(target_ms<=15000||(!m->has_video&&m->has_audio))
    return player_ff_reopen_seek(m,target_ms);
 return false;
}
#endif
