/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "studio_wav.h"
#include "audio_pcm.h"
#include "main_volume.h"
#include "hw.h"
#include "about.h"
#include "rear_power.h"
#include "backlight.h"
#include "pixel.h"
#include <dirent.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sound/asound.h>
#include <stdlib.h>
#include <time.h>
#include "deck_lights.h"
#include "bank_pages.h"
enum { MAX_LIST=256, SCAN_LIMIT=4096, WINDOW=128, PCM_BATCH=2048, ROWS=8, BANDS=24 };
typedef struct { char name[STUDIO_NAME+1]; } Recording;
static Recording entries[MAX_LIST];
static unsigned count,index_at,view;
static int folder=-1,midi=-1,track=-1;
static bool capped,playing,audio,preview,done,missing_recordings,shift,dirty=true;
static volatile sig_atomic_t active=1;
static uint64_t frame,preview_end,cut;
static StudioWav wav;
static struct stat ident;
static char selected[STUDIO_NAME+1],status_line[54];
static int16_t window[WINDOW][2];
static int64_t draw_at,status_until,visual_at;
static pthread_t pcm_job;
static bool pcm_live;
static atomic_bool pcm_stop,pcm_done;
static atomic_uint_fast64_t pcm_frame;
static atomic_uint pcm_volume=128u,pcm_peak[2];
static void pcm_push_peak(unsigned side,unsigned peak){
 unsigned was=atomic_load_explicit(&pcm_peak[side],memory_order_relaxed);
 while(peak>was&&!atomic_compare_exchange_weak_explicit(&pcm_peak[side],&was,peak,
                  memory_order_relaxed,memory_order_relaxed)){}
}
static int pcm_result;
static const Skin *skin;
static unsigned k3_zone=THEME_COUNT;
static unsigned studio_k3(unsigned old,unsigned v){
 const unsigned raw=v*THEME_COUNT/128;
 if(old<THEME_COUNT){
    if(raw==old+1&&v<((raw*128+THEME_COUNT-1)/THEME_COUNT)+3)return old;
    if(raw+1==old&&v+3>=((old*128+THEME_COUNT-1)/THEME_COUNT))return old;
 }
 return raw;
}
static RearPower rear;
static EmuBacklight backlight;
enum Page { BROWSER,PLAYER,DELETE,TRIM_PICK,TRIM_SAVE_CHOICE,TRIM_REPLACE_CONFIRM,BUSY };
static enum Page page,delete_return;
static bool confirm, trim_after;
static atomic_bool job_done,job_cancel;
static pthread_t job;
static bool job_active;
static int job_error;
static char job_name[STUDIO_NAME+1];
static bool replace_selected,replace_confirmed;
static struct { char source[STUDIO_NAME+1];struct stat identity;
                uint64_t from,to;bool replace; } job_request;
static int64_t now_ms(void){
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void finish(int x){(void)x;active=0;}
static void notice(const char *s){
 snprintf(status_line,sizeof status_line,"%s",s);status_until=now_ms()+3200;dirty=true;
}
static const char *path_error(int e){
 if(e==ENOSPC)return "SD FULL / NOT SAVED";
 if(e==EROFS||e==EACCES||e==EPERM)return "SD IS READ ONLY";
 if(e==ENOENT||e==ESTALE||e==EIO||e==ENODEV)return "SD OR FILE UNAVAILABLE";
 if(e==ENOTSUP||e==ENOSYS)return "SAFE SAVE NOT SUPPORTED HERE";
 return "STORAGE ERROR";
}
static void name_for_screen(char *dst,size_t cap,const char *src){
 size_t i=0;
 for(;i+1<cap&&src[i];i++){
  unsigned char v=(unsigned char)src[i];
  dst[i]=(v>=32&&v<=126)?(char)v:'?';
 }
 dst[i]=0;
 if(src[i]&&i>=3)memcpy(dst+i-3,"...",3);
}
static int cmp_entry(const void *a,const void *b){
 return strcasecmp(((const Recording *)b)->name,((const Recording *)a)->name);
}
static void scan(void){
 count=0;capped=false;
 if(folder<0)return;
 int fd=openat(folder,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
 if(fd<0){notice(path_error(errno));return;}
 DIR *d=fdopendir(fd);if(!d){close(fd);notice(path_error(errno));return;}
 struct dirent *e;
 unsigned visited=0;
 for(;;){
   errno=0;e=readdir(d);
   if(!e){if(errno)notice(path_error(errno));break;}
   if(++visited>SCAN_LIMIT){capped=true;break;}
   if(!studio_wav_name(e->d_name))continue;
   struct stat st;
   if(fstatat(folder,e->d_name,&st,AT_SYMLINK_NOFOLLOW)||!S_ISREG(st.st_mode))continue;
   if(count==MAX_LIST){capped=true;break;}
   snprintf(entries[count++].name,sizeof entries[0].name,"%s",e->d_name);
 }
 closedir(d);qsort(entries,count,sizeof entries[0],cmp_entry);
 if(!count)index_at=0;else if(index_at>=count)index_at=count-1;
 dirty=true;
}
static int surface(void){
 FILE*f=fopen("/proc/asound/cards","r");char line[256],p[48];int n;
 if(!f)return -1;
 while(fgets(line,sizeof line,f))if(strstr(line,"Control Surface")&&sscanf(line,"%d",&n)==1){
   fclose(f);snprintf(p,sizeof p,"/dev/snd/midiC%dD0",n);
   int fd=open(p,O_RDWR|O_NONBLOCK|O_CLOEXEC);
   if(fd<0)return fd;
   for(int stream=SNDRV_RAWMIDI_STREAM_OUTPUT;stream<=SNDRV_RAWMIDI_STREAM_INPUT;stream++){
     struct snd_rawmidi_params prm={.stream=stream,.buffer_size=4096,.avail_min=1,
                                    .mode=SNDRV_RAWMIDI_MODE_FRAMING_NONE};
     if(ioctl(fd,SNDRV_RAWMIDI_IOCTL_PARAMS,&prm)<0){int e=errno;close(fd);errno=e;return -1;}
   }
   return fd;
 }
 fclose(f);return -1;
}
static void rect(int x,int y,int w,int h,uint32_t c){
 for(int j=y<0?0:y;j<y+h&&j<240;j++)
  for(int i=x<0?0:x;i<x+w&&i<320;i++)hw_fb[j*hw_stride+i]=c;
}
static void glyph_text(int x,int y,const char *s,int k,uint32_t c){
 for(;*s;s++,x+=6*k){
   unsigned char a=(unsigned char)*s;if(a>='a'&&a<='z')a-=32;
   int n=a>='A'&&a<='Z'?a-'A':a>='0'&&a<='9'?26+a-'0':-1;
   if(n>=0)for(int r=0;r<7;r++)for(int col=0;col<5;col++)if(glyphs[n][r]&(16>>col))rect(x+col*k,y+r*k,k,k,c);
   if(a=='.'||a==':')rect(x+2*k,y+6*k,k,k,c);
   if(a==':')rect(x+2*k,y+2*k,k,k,c);
   if(a=='?'){
    static const uint8_t q[7]={14,17,1,2,4,0,4};
    for(int r=0;r<7;r++)for(int col=0;col<5;col++)
      if(q[r]&(16>>col))rect(x+col*k,y+r*k,k,k,c);
   }
   if(a=='-'||a=='_')rect(x,y+(a=='-'?3:6)*k,4*k,k,c);
   if(a=='+'){rect(x,y+3*k,5*k,k,c);rect(x+2*k,y+k,k,5*k,c);}
   if(a=='/')for(int r=0;r<5;r++)rect(x+(4-r)*k,y+(r+1)*k,k,k,c);
 }
}
static void center(int y,const char *s,int k,uint32_t c){glyph_text((320-(int)strlen(s)*6*k)/2,y,s,k,c);}
static void edge_line(int x,int y,int x1,int y1,uint32_t c){
 int dx=abs(x1-x),sx=x<x1?1:-1,dy=-abs(y1-y),sy=y<y1?1:-1,e=dx+dy;
 for(;;){rect(x,y,1,1,c);if(x==x1&&y==y1)break;int e2=2*e;
  if(e2>=dy){e+=dy;x+=sx;}if(e2<=dx){e+=dx;y+=sy;}
 }
}
static int16_t wav_sample(const unsigned char *p){
 unsigned raw=p[0]|((unsigned)p[1]<<8);
 return (int16_t)(raw>=32768?(int)raw-65536:(int)raw);
}
static void refresh_window(void){
 if(track<0||!wav.frames)return;
 unsigned char buf[WINDOW*4];
 uint64_t first=frame<(uint64_t)WINDOW?0:frame-WINDOW;
 if(!playing&&frame+WINDOW<=wav.frames)first=frame;
 size_t n=(wav.frames-first<WINDOW)?(size_t)(wav.frames-first):WINDOW;
 memset(window,0,sizeof window);
 if(!studio_pread(track,buf,n*wav.channels*2,wav.data+first*wav.channels*2))return;
 for(size_t i=0;i<n;i++){
   window[i][0]=wav_sample(buf+i*wav.channels*2);
   window[i][1]=wav.channels==2?wav_sample(buf+i*4+2):window[i][0];
 }
}
#include "studio_visuals.h"
static void graph(void){
 studio_draw_visualizer(12,75,296,89,window,WINDOW,BANDS,view,skin,rect,edge_line);
}
static void clock_label(char out[16],uint64_t at){
 uint64_t sec=wav.rate?at/wav.rate:0;
 unsigned ms=wav.rate?(unsigned)((at%wav.rate)*1000/wav.rate):0;
 snprintf(out,16,"%02llu:%02u.%03u",(unsigned long long)(sec/60),(unsigned)(sec%60),ms);
}
static const unsigned seek_steps_ms[]={10,50,250,1000};
enum { STUDIO_SEEK_MAX=3, STUDIO_PLUS_NOTE=54, STUDIO_MINUS_NOTE=55 };
static unsigned seek_step=STUDIO_SEEK_MAX;
static bool seek_plus_held,seek_minus_held;
enum { STUDIO_B1=1, STUDIO_B2=2, STUDIO_B3=4, STUDIO_PLAY=8,
       STUDIO_STOP=16, STUDIO_SHIFT=32, STUDIO_PAD_BANK=64,
       STUDIO_PLUS=128,STUDIO_MINUS=256 };
static DeckLights studio_lamps;
static unsigned previous_keys=~0u, previous_bank, previous_mode,pad_mode=LIGHT_OFF;
static bool fader_seen;
static uint64_t pads_at;
static unsigned meter_level[2];
static int64_t meter_at;
static unsigned meter_mask(unsigned side,int64_t now){
 static const unsigned threshold[]={1036,2920,6538,13045,26028};
 if(!playing||rear.menu){
   atomic_store_explicit(&pcm_peak[side],0,memory_order_relaxed);meter_level[side]=0;
 }else if(now>=meter_at){
   unsigned peak=atomic_exchange_explicit(&pcm_peak[side],0,memory_order_relaxed);
   unsigned n=0;while(n<5&&peak>=threshold[n])n++;
   if(peak==0)meter_level[side]=0;
   else if(n>=meter_level[side])meter_level[side]=n;
   else meter_level[side]--;
 }
 return (1u<<meter_level[side])-1;
}
static bool delete_available(void){return page==PLAYER||(page==BROWSER&&count);}
static unsigned studio_keys(void){
 if(rear.menu)return rear.menu==1?STUDIO_PLAY|STUDIO_STOP:rear.menu!=2?STUDIO_STOP:0;
 unsigned keys=STUDIO_B3|(playing?STUDIO_STOP:0)|(delete_available()?STUDIO_SHIFT:0);
 if(page==BROWSER)return keys|STUDIO_B2|(count?STUDIO_PLAY:0)|(count>ROWS?STUDIO_PAD_BANK:0);
 if(page==PLAYER)return keys|STUDIO_B1|STUDIO_B2|STUDIO_PLAY|
    (seek_step>0?STUDIO_MINUS:0)|(seek_step<STUDIO_SEEK_MAX?STUDIO_PLUS:0);
 if(page==TRIM_SAVE_CHOICE&&((trim_after?0:cut)<(trim_after?cut:wav.frames)))
    return keys|STUDIO_PLAY;
 if(page==BUSY&&atomic_load_explicit(&job_cancel,memory_order_relaxed))return 0;
 return keys;
}
static void studio_lights_tick(void){
 unsigned keys=studio_keys();
 int64_t now=now_ms();unsigned left=meter_mask(0,now),right=meter_mask(1,now);
 if(now>=meter_at)meter_at=now+50;
 unsigned state=keys|(left<<10)|(right<<18);
 unsigned bank=keys&STUDIO_PAD_BANK?bank_page_lamps((int)(index_at/ROWS)):0;
 unsigned mode=rear.menu?LIGHT_OFF:pad_mode;
 bool animate=mode!=LIGHT_OFF&&(uint64_t)now>=pads_at;
 deck_light_send(midi,&studio_lamps);
 if(studio_lamps.sent!=studio_lamps.len||
    (!animate&&state==previous_keys&&bank==previous_bank&&mode==previous_mode))return;
 if(animate){pads_at=(uint64_t)now+100;studio_lamps.frame++;}
 unsigned char lights[128]={0};
 if(keys&STUDIO_STOP)lights[81]=8;
 if(keys&STUDIO_SHIFT)lights[49]=8;
 if(keys&STUDIO_PLAY)lights[82]=8;
 if(keys&STUDIO_PAD_BANK)lights[35]=8;
 if(keys&STUDIO_PLUS)lights[STUDIO_PLUS_NOTE]=8;
 if(keys&STUDIO_MINUS)lights[STUDIO_MINUS_NOTE]=8;
 /* The documented AC50 key backlights do not include B1–B3; their active
    functions are in the LCD soft-key header, not guessed MIDI CC values. */
 /* The base frame would emit zero meter changes if its saved bars had
    been nonzero. Own the two meter bytes independently, reserving room. */
 studio_lamps.meters[0]=studio_lamps.meters[1]=0;
 deck_light_frame(&studio_lamps,mode,false,lights,bank);
 pad_color_msg(studio_lamps.bytes+DECK_FADER_OFFSET,FADER_LIGHT_INDEX,0,0,0); /* pads only */
 deck_cc(studio_lamps.bytes+studio_lamps.len,83,left);studio_lamps.len+=3;
 deck_cc(studio_lamps.bytes+studio_lamps.len,84,right);studio_lamps.len+=3;
 deck_light_send(midi,&studio_lamps);previous_keys=state;previous_bank=bank;previous_mode=mode;
}
static void paint_softkeys(void){
 unsigned keys=studio_keys();
 const char *names[3]= {
    shift&&page!=BUSY?"EMUPLER":page==PLAYER?"VIEW":"",
    page==PLAYER?"TRIM":page==BROWSER?"REFRESH":"",
    shift&&delete_available()?"DELETE":page==BROWSER?"EXIT":page==BUSY?"CANCEL":"BACK"
 };
 for(unsigned i=0;i<3;i++){
   bool usable=(keys&(1u<<i))!=0||(shift&&i==0&&page!=BUSY);int x=5+105*(int)i;
   const char soft[]={'B',(char)('1'+i),0};
   uint32_t ink=usable?skin->accent:skin->muted;
   rect(x,3,100,21,skin->bg);
   rect(x,3,20,21,ink);glyph_text(x+4,10,soft,1,skin->bg);
   if(usable)glyph_text(x+61-(int)strlen(names[i])*3,10,names[i],1,skin->ink);
 }
}
/* One chooser geometry for all Trim steps. Bounds include the true 5x7
 * glyph width, not the trailing inter-character advance. */
enum { TRIM_X=8, TRIM_Y=73, TRIM_W=304, TRIM_H=96,
       TRIM_CELL_X=15, TRIM_CELL_Y=108, TRIM_CELL_W=142,
       TRIM_CELL_H=34, TRIM_CELL_GAP=6, TRIM_PAD=5 };
static int trim_text_width(size_t n,int scale){return n?(int)((n*6u-1u)*(size_t)scale):0;}
static void trim_line(int x,int y,int w,const char *label,int scale,uint32_t ink){
 const int limit=w-2*TRIM_PAD;
 char clipped[54];
 size_t n=strnlen(label,sizeof clipped-1u);
 if(trim_text_width(n,scale)>limit)scale=1;
 if(trim_text_width(n,scale)>limit){
   size_t total=(size_t)((limit+1)/6);
   if(total<4u||total>=sizeof clipped)return;
   memcpy(clipped,label,total-3u);
   memcpy(clipped+total-3u,"...",4u);
   label=clipped;n=total;
 }
 glyph_text(x+(w-trim_text_width(n,scale))/2,y,label,scale,ink);
}
static void trim_cell(unsigned idx,const char *line1,const char *line2,bool selected){
 const int x=TRIM_CELL_X+(TRIM_CELL_W+TRIM_CELL_GAP)*(int)idx;
 const uint32_t ink=selected?skin->bg:skin->ink;
 rect(x,TRIM_CELL_Y,TRIM_CELL_W,TRIM_CELL_H,selected?skin->accent:skin->bg);
 if(line2){
   trim_line(x,TRIM_CELL_Y+2,TRIM_CELL_W,line1,2,ink);
   trim_line(x,TRIM_CELL_Y+18,TRIM_CELL_W,line2,2,ink);
 }else trim_line(x,TRIM_CELL_Y+10,TRIM_CELL_W,line1,2,ink);
}
static void draw_trim(void){
 const bool danger=page==TRIM_REPLACE_CONFIRM;
 const char *title=page==TRIM_PICK?"TRIM AT PLAYHEAD":danger?"REPLACE ORIGINAL WAV?":"SAVE TRIM";
 const char *detail="";
 const char *hint;
 rect(TRIM_X,TRIM_Y,TRIM_W,TRIM_H,skin->block);
 rect(TRIM_X,TRIM_Y,TRIM_W,3,skin->accent);
 rect(TRIM_X,TRIM_Y+3,1,TRIM_H-3,skin->accent);
 rect(TRIM_X+TRIM_W-1,TRIM_Y+3,1,TRIM_H-3,skin->accent);
 rect(TRIM_X,TRIM_Y+TRIM_H-1,TRIM_W,1,skin->accent);
 trim_line(TRIM_X,82,TRIM_W,title,2,danger?skin->alt:skin->accent);
 if(page==TRIM_PICK){
   char mark[16];clock_label(mark,cut);
   trim_line(TRIM_X,99,TRIM_W,mark,1,skin->muted);
   trim_cell(0,"KEEP BEFORE","PLAYHEAD",trim_after);
   trim_cell(1,"KEEP AFTER","PLAYHEAD",!trim_after);
   detail="K1: SET CUT";
   hint="TURN DATA / PRESS: NEXT / B3: BACK";
 }else if(danger){
   trim_cell(0,"CANCEL",NULL,!replace_confirmed);
   trim_cell(1,"REPLACE",NULL,replace_confirmed);
   hint="TURN DATA / PRESS TO CONFIRM / B3: BACK";
 }else{
   trim_cell(0,"SAVE COPY",NULL,!replace_selected);
   trim_cell(1,"OVERWRITE","ORIGINAL",replace_selected);
   detail=playing?"PREVIEW PLAYING / STOP: STOP":((trim_after?0:cut)<(trim_after?cut:wav.frames)?"PLAY: PREVIEW":"EMPTY RANGE");
   hint="TURN DATA / PRESS TO CHOOSE / B3: BACK";
 }
 trim_line(TRIM_X,145,TRIM_W,detail,1,skin->muted);
 trim_line(TRIM_X,157,TRIM_W,hint,1,skin->muted);
}
static void draw(void){
 rect(0,0,320,240,skin->bg);rect(0,0,320,32,skin->block);
 paint_softkeys();
 rect(0,27,320,18,skin->bg);rect(0,215,320,25,skin->block);
 rect(0,215,320,1,skin->accent);
 glyph_text(12,29,"STUDIO",2,skin->ink);
 glyph_text(101,33,page==BROWSER?"RECORDINGS":page==PLAYER?"PLAYER":"EDITOR",1,skin->accent);
 if(page==BROWSER){
   if(folder<0&&!missing_recordings)center(91,"RECORDINGS FOLDER UNAVAILABLE",1,skin->ink);
   else if(!count){center(91,"NO WAV RECORDINGS",2,skin->ink);center(113,"PRESS SAMPLE IN GAME TO RECORD",1,skin->muted);}
   unsigned first=index_at/ROWS*ROWS;
   for(unsigned i=0;i<ROWS&&first+i<count;i++){
     int y=50+18*(int)i;const bool on=first+i==index_at;
     rect(10,y-4,300,16,on?skin->accent:skin->block);rect(13,y-2,3,12,skin->bg);
     char title[47];name_for_screen(title,sizeof title,entries[first+i].name);
     glyph_text(20,y,title,1,on?skin->bg:skin->ink);
   }
   char label[32];snprintf(label,sizeof label,"%u / %u%s",count?index_at+1:0,count,capped?"+":"");
   center(198,label,1,skin->accent);
   if(count>ROWS){
     char letter=bank_page_letter((int)(index_at/ROWS));
     if(letter){char hint[]={'P','A','G','E',' ',letter,0};glyph_text(12,198,hint,1,skin->accent);}
     center(220,"DATA: OPEN / PLAY: START / PAD BANK: PAGE",1,skin->ink);
     center(231,"B3: EXIT",1,skin->muted);
   }else center(222,count?"DATA: OPEN / PLAY: START / B3: EXIT":"B3: EXIT",1,skin->ink);
 }else{
   char title[48],a[16],b[16],line[54];name_for_screen(title,sizeof title,selected);
   glyph_text(12,48,title,1,skin->ink);
   static const char *const labels[]={"WAVEFORM","SPECTRUM","STEREO X/Y"};
   rect(12,59,296,14,skin->block);rect(12,59,88,14,skin->accent);glyph_text(18,63,labels[view],1,skin->bg);glyph_text(248,63,playing?"PLAYING":"PAUSED",1,skin->accent);
   graph();
   clock_label(a,frame);clock_label(b,wav.frames);
   snprintf(line,sizeof line,"%s / %s   %u HZ %s",a,b,wav.rate,wav.channels==1?"MONO":"STEREO");
   glyph_text(12,174,line,1,skin->ink);
   rect(12,188,296,6,skin->block);
   if(wav.frames)rect(12,188,(int)(296*frame/wav.frames),6,skin->accent);
   if(page==PLAYER){
     snprintf(line,sizeof line,"DATA: SEEK / K1: JUMP / +/-: %u MS",seek_steps_ms[seek_step]);
     center(203,line,1,skin->ink);
     center(222,playing?"PLAY: PAUSE / STOP: STOP / B3: BACK":"PLAY: START / B3: BACK",1,skin->ink);
   }
 }
 if(status_line[0]){rect(5,211,310,9,skin->block);center(212,status_line,1,skin->alt);}
 if(page==TRIM_PICK||page==TRIM_SAVE_CHOICE||page==TRIM_REPLACE_CONFIRM)draw_trim();
 if(page==DELETE||page==BUSY){
   rect(8,73,304,96,skin->block);rect(8,73,304,3,skin->accent);rect(12,108,296,33,skin->bg);
   if(page==DELETE){
     center(82,"DELETE RECORDING?",2,skin->alt);
     center(111,"CANCEL      DELETE",2,skin->ink);
     rect(confirm?178:86,128,56,2,confirm?skin->alt:skin->accent);
     center(150,"TURN DATA / PRESS TO CONFIRM / B3: BACK",1,skin->muted);
   }else{
     bool canceling=atomic_load_explicit(&job_cancel,memory_order_relaxed);
     center(88,canceling?"CANCELING":"SAVING TRIM",2,skin->accent);
     if(!canceling)center(131,"B3: CANCEL",1,skin->ink);
   }
 }
 if(rear.menu)power_paint(hw_fb,hw_stride,rear.menu,rear.choose,skin);
 hw_screen_flush(0,0,320,240);dirty=false;
}
/* Keep the SD-to-PCM producer independent of synchronous DRM dirty ioctl.
 * On the real LCD (unlike QEMU) a frame upload may stall longer than the
 * audio buffer. The UI can redraw or sleep without starving this worker. */
static void *pcm_producer(void *unused){
 (void)unused;
 uint64_t pos=atomic_load(&pcm_frame),limit=preview?preview_end:wav.frames;
 uint64_t frames_audio=0;unsigned frac=0,volume_seen=128;
 int64_t next=now_ms(),drain=0,max_late=0;unsigned resets=0;
 int error=0;
 const struct timespec nap={0,2000000L};
 while(!atomic_load_explicit(&pcm_stop,memory_order_relaxed)){
   int64_t now=now_ms();
   if(now<next){nanosleep(&nap,NULL);continue;}
   unsigned v=atomic_load_explicit(&pcm_volume,memory_order_relaxed);
   if(v<128&&v!=volume_seen){emu_audio_set_volume(v);volume_seen=v;}
   if(pos>=limit){
     if(!drain){
       uint64_t start_frames=((uint64_t)wav.rate*65+999)/1000;
       int16_t silence[PCM_BATCH*2]={0};
       while(frames_audio<start_frames){
         uint64_t n=start_frames-frames_audio;if(n>PCM_BATCH)n=PCM_BATCH;
         emu_audio_batch(silence,(size_t)n);frames_audio+=n;
       }
       drain=now+120;
     }
     if(now>=drain)break;
     next=now+4;continue;
   }
   int64_t late=now-next;if(late>max_late)max_late=late;
   /* Never try to flush a huge accumulated burst after an SD stall. */
   if(late>40){next=now;resets++;}
   unsigned paced=wav.rate+frac;
   uint64_t chunk=paced/100;frac=paced%100;
   if(chunk>PCM_BATCH)chunk=PCM_BATCH;
   if(chunk>limit-pos)chunk=limit-pos;
   unsigned char raw[PCM_BATCH*4];int16_t pcm[PCM_BATCH*2];
   if(!studio_pread(track,raw,(size_t)chunk*wav.channels*2,wav.data+pos*wav.channels*2)){
      error=errno?errno:EIO;break;
   }
   unsigned peaks[2]={0};
   for(size_t i=0;i<(size_t)chunk;i++){
     pcm[i*2]=wav_sample(raw+i*wav.channels*2);
     pcm[i*2+1]=wav.channels==2?wav_sample(raw+i*4+2):pcm[i*2];
     unsigned l=(unsigned)abs((int)pcm[i*2]),r=(unsigned)abs((int)pcm[i*2+1]);
     if(l>peaks[0])peaks[0]=l;
     if(r>peaks[1])peaks[1]=r;
   }
   pcm_push_peak(0,peaks[0]);pcm_push_peak(1,peaks[1]);
   emu_audio_batch(pcm,(size_t)chunk);
   frames_audio+=chunk;pos+=chunk;next+=10;
   atomic_store_explicit(&pcm_frame,pos,memory_order_relaxed);
 }
 if(getenv("EMUPLER_STUDIO_QA"))
   fprintf(stderr,"studio pcm: frames=%llu max_late_ms=%lld reschedules=%u error=%d\n",
       (unsigned long long)frames_audio,(long long)max_late,resets,error);
 pcm_result=error;atomic_store_explicit(&pcm_done,true,memory_order_release);return NULL;
}
static void audio_stop(void){
 playing=false;
 if(pcm_live){
   atomic_store_explicit(&pcm_stop,true,memory_order_relaxed);
   pthread_join(pcm_job,NULL);pcm_live=false;
   frame=atomic_load_explicit(&pcm_frame,memory_order_relaxed);
 }
 if(audio){emu_audio_close();audio=false;}
 dirty=true;
}
static void audio_start(void){
 if(track<0||playing)return;
 if(frame>=wav.frames)frame=0;
 unsigned volume=atomic_load_explicit(&pcm_volume,memory_order_relaxed);
 if(volume<=127)emu_audio_seed_volume(volume);
 if(emu_audio_open(wav.rate)<0){notice("NO PCM PLAYBACK DEVICE");return;}
 audio=true;atomic_store(&pcm_frame,frame);atomic_store(&pcm_done,false);
 atomic_store(&pcm_stop,false);pcm_result=0;
 int e=pthread_create(&pcm_job,NULL,pcm_producer,NULL);
 if(e){audio_stop();notice("COULD NOT START PCM PLAYBACK");return;}
 pcm_live=playing=true;visual_at=now_ms();dirty=true;
}
static void track_close(void){audio_stop();if(track>=0)close(track);track=-1;memset(window,0,sizeof window);}
static bool track_open_named(const char *name){
 StudioWav next;struct stat next_ident;
 int fd=studio_wav_open(folder,name,&next,&next_ident);
 if(fd<0){notice(errno==EINVAL?"ONLY PCM16 WAV MONO OR STEREO":path_error(errno));return false;}
 track_close();snprintf(selected,sizeof selected,"%s",name);
 track=fd;wav=next;ident=next_ident;
 frame=0;preview=false;page=PLAYER;refresh_window();dirty=true;return true;
}
static bool track_open(void){return count&&track_open_named(entries[index_at].name);}
static void playback(int64_t now){
 if(!playing)return;
 if(atomic_load_explicit(&pcm_done,memory_order_acquire)){
   int e=pcm_result;audio_stop();
   if(e)notice("SD READ FAILED / PLAYBACK STOPPED");
 }
 if(now>=visual_at){
   frame=atomic_load_explicit(&pcm_frame,memory_order_relaxed);
   refresh_window();dirty=true;visual_at=now+90;
 }
}
static uint64_t range_start(void){return trim_after?0:cut;}
static uint64_t range_end(void){return trim_after?cut:wav.frames;}
static void *trim_worker(void *arg){
 (void)arg;
 int result=(job_request.replace?studio_wav_trim_replace:studio_wav_trim)(
   folder,job_request.source,&job_request.identity,job_request.from,job_request.to,&job_cancel,job_name);
 job_error=result?errno:0;
 atomic_store_explicit(&job_done,true,memory_order_release);return NULL;
}
static void trim_save(bool replace){
 audio_stop();preview=false;frame=cut;
 if(range_start()>=range_end()){notice("EMPTY TRIM / NOT SAVED");return;}
 snprintf(job_request.source,sizeof job_request.source,"%s",selected);
 job_request.identity=ident;job_request.from=range_start();job_request.to=range_end();job_request.replace=replace;
 atomic_store(&job_done,false);atomic_store(&job_cancel,false);
 int e=pthread_create(&job,NULL,trim_worker,NULL);
 if(e){notice("COULD NOT START TRIM");return;}
 job_active=true;page=BUSY;dirty=true;
}
static void check_job(void){
 if(!job_active||!atomic_load_explicit(&job_done,memory_order_acquire))return;
 pthread_join(job,NULL);job_active=false;page=PLAYER;
 if(job_error)notice(job_error==ECANCELED?"TRIM CANCELED":path_error(job_error));
 else if(track_open_named(job_name)){
   scan();
   for(unsigned i=0;i<count;i++)if(!strcmp(entries[i].name,job_name)){index_at=i;break;}
   char safe[38],msg[54];name_for_screen(safe,sizeof safe,job_name);
   snprintf(msg,sizeof msg,"%s %s",job_request.replace?"REPLACED":"SAVED",safe);notice(msg);
 }else{
   track_close();page=BROWSER;scan();notice("WAV SAVED / COULD NOT OPEN");
 }
 refresh_window();dirty=true;
}
static void seek_to(int dir,bool fast){
 if(track<0)return;
 bool was_playing=playing;audio_stop();
 uint64_t amount=((uint64_t)wav.rate*seek_steps_ms[seek_step]+500)/1000;
 if(fast&&seek_step==STUDIO_SEEK_MAX)amount*=5;
 frame=dir<0?(frame>amount?frame-amount:0):(wav.frames-frame>amount?frame+amount:wav.frames);
 refresh_window();
 if(was_playing&&frame<wav.frames)audio_start();
}
static void do_delete(void){
 if(!confirm){page=delete_return;if(page==BROWSER)track_close();dirty=true;return;}
 audio_stop();
 if(!studio_same_file(folder,selected,&ident)||unlinkat(folder,selected,0)){
   notice(path_error(errno));page=delete_return;return;
 }
 track_close();page=BROWSER;scan();notice("RECORDING DELETED");
}
static void back_action(void){
 if(page==BUSY){atomic_store(&job_cancel,true);dirty=true;return;}
 if(page==BROWSER){done=true;return;}
 if(page==DELETE){page=delete_return;if(page==BROWSER)track_close();dirty=true;return;}
 if(page==TRIM_REPLACE_CONFIRM){page=TRIM_SAVE_CHOICE;replace_selected=false;dirty=true;return;}
 if(page==TRIM_SAVE_CHOICE){audio_stop();preview=false;frame=cut;page=TRIM_PICK;dirty=true;return;}
 if(page==TRIM_PICK){audio_stop();preview=false;frame=cut;page=PLAYER;refresh_window();return;}
 track_close();page=BROWSER;scan();
}
static void control(unsigned st,unsigned key,unsigned val){
 if((st==0x90||st==0x80)&&key==49){shift=st==0x90&&val;dirty=true;return;}
 if(st==0xb0&&key==EMU_LCD_CC){bl_knob(&backlight,val);return;}
 if(st==0xb0&&key==19){atomic_store(&pcm_volume,val);return;}
 if(!rear.menu&&page!=BUSY&&about_key(st,key,val,shift)){
   seek_plus_held=seek_minus_held=false;dirty=true;return;
 }
 if((st==0x90||st==0x80)&&(key==STUDIO_PLUS_NOTE||key==STUDIO_MINUS_NOTE)){
   bool plus=key==STUDIO_PLUS_NOTE, down=st==0x90&&val;
   bool *held=plus?&seek_plus_held:&seek_minus_held;
   if(down&&!*held&&!rear.menu&&page==PLAYER){
     if(plus&&seek_step<STUDIO_SEEK_MAX){seek_step++;dirty=true;}
     if(!plus&&seek_step>0){seek_step--;dirty=true;}
   }
   *held=down;return;
 }
 if(rear.menu){power_key(&rear,st,key,val);dirty=true;return;}
 if(st==0xb0&&key==16&&val<128&&(page==PLAYER||page==TRIM_PICK)&&track>=0){
   uint64_t target=(wav.frames*val+63)/127;
   if(target!=(page==TRIM_PICK?cut:frame)){
     audio_stop();preview=false;frame=target;
     if(page==TRIM_PICK)cut=target;
     refresh_window();dirty=true;
   }
   return;
 }
 if(st==0xb0&&key==20){
   unsigned next=deck_fader_mode(pad_mode,val,fader_seen);fader_seen=true;
   if(next!=pad_mode){
     pad_mode=next;studio_lamps.frame=0;pads_at=0;
     char feedback[48];snprintf(feedback,sizeof feedback,"PADS: %s",deck_light_labels[next]);notice(feedback);
   }
   return;
 }
 if(st==0xb0&&key==18&&val<128){
   unsigned k=studio_k3(k3_zone,val);
   if(k!=k3_zone){k3_zone=k;skin=&themes[k];dirty=true;}
   return;
 }
 if(st==0xb0&&key==100&&val){
   int dir=val<=64?1:-1;
   if(page==BROWSER&&count){index_at=(unsigned)(((int)index_at+(int)count+dir)%(int)count);dirty=true;}
   else if(page==PLAYER)seek_to(dir,val!=1&&val!=127);
   else if(page==TRIM_PICK){audio_stop();preview=false;frame=cut;trim_after=!trim_after;dirty=true;}
   else if(page==TRIM_SAVE_CHOICE){replace_selected=!replace_selected;dirty=true;}
   else if(page==TRIM_REPLACE_CONFIRM){replace_confirmed=!replace_confirmed;dirty=true;}
   else if(page==DELETE){confirm=!confirm;dirty=true;}
   return;
 }
 if(st!=0x90||!val)return;
 if(key==35&&page==BROWSER&&count>ROWS){
   unsigned next=(index_at/ROWS+1)*ROWS;index_at=next<count?next:0;dirty=true;return;
 }
 if(key==81){if(playing)audio_stop();return;}
 if(key==14){
   if(shift&&delete_available()){
      enum Page origin=page;
      if(page==BROWSER&&!track_open())return;
      audio_stop();confirm=false;delete_return=origin;page=DELETE;dirty=true;
   }else back_action();
   return;
 }
 if(page==BUSY)return;
 if(key==111){
   if(page==BROWSER)track_open();
   else if(page==TRIM_PICK){audio_stop();preview=false;frame=cut;
     if(range_start()>=range_end())notice("EMPTY TRIM / NOT SAVED");
     else{replace_selected=false;page=TRIM_SAVE_CHOICE;dirty=true;}
   }else if(page==TRIM_SAVE_CHOICE){
     audio_stop();preview=false;frame=cut;
     if(replace_selected){replace_confirmed=false;page=TRIM_REPLACE_CONFIRM;dirty=true;}
     else trim_save(false);
   }else if(page==TRIM_REPLACE_CONFIRM){
     if(replace_confirmed)trim_save(true);
     else{page=TRIM_SAVE_CHOICE;replace_selected=false;dirty=true;}
   }
   else if(page==DELETE)do_delete();
   else if(page==PLAYER){if(playing)audio_stop();else audio_start();}
 }else if(key==82){
   if(page==BROWSER){if(track_open())audio_start();}
   else if(page==PLAYER){if(playing)audio_stop();else audio_start();}
   else if(page==TRIM_SAVE_CHOICE){
     if(playing)audio_stop();
     else if(range_start()<range_end()){frame=range_start();preview_end=range_end();preview=true;audio_start();}
   }
 }else if(key==12&&page==PLAYER){view=(view+1)%3;dirty=true;}
 else if(key==13&&page==BROWSER)scan();
 else if(key==13&&page==PLAYER){audio_stop();cut=frame;trim_after=true;page=TRIM_PICK;dirty=true;}

}
#include "cinema.h"
/* Standalone Player entry exclusively. Studio/record/trim not exposed. */
int main(int argc,char **argv){
 if(argc==2&&!strcmp(argv[1],"--restore-backlight")){
  const char*state=getenv("EMUPLER_STATE_DIR");
  if(!state||!state[0])return 2;
  if(bl_number(state,"backlight-snapshot")<0)return 0;
  return bl_restore(EMU_BL_CLASS,state)?0:1;
 }
 if(argc==3&&!strcmp(argv[1],"--player")&&argv[2][0]=='/')
  return cinema(argv[2],true);
 return 2;
}
