/* SPDX-License-Identifier: GPL-3.0-or-later
 * Player profile: FFmpeg MP4/MKV/AVI/MPG + MP3/FLAC/OGG/OPUS/M4A/WAV + legacy .rgb565. */
#include <sys/resource.h>
#include "cinema_files.h"
#include "player_controls.h"
#include "player_ff.h"

enum { CUES=512, FILM_ROWS=7, FILM_ENTRIES=256, VIS_WINDOW=128, VIS_BANDS=24 };
typedef struct { int first,end; char text[2][192]; } Cue;
typedef struct { int dir_idx; int kind; char name[FILM_NAME+1]; } PlayerEntry;
static Cue captions[CUES];
static unsigned cue_count;
static PlayerEntry films[FILM_ENTRIES];

static int film_compare(const void *a,const void *b){
 const PlayerEntry *pa=a,*pb=b;
 int order=strcasecmp(pa->name,pb->name);
 return order?order:strcmp(pa->name,pb->name);
}

static void scan_media_dir(int dir,int dir_idx,unsigned *count){
 if(dir<0)return;
 int copy=dup(dir);
 if(copy<0)return;
 DIR *d=fdopendir(copy);
 if(!d){close(copy);return;}
 unsigned scanned=0;struct dirent *e;
 while(*count<FILM_ENTRIES&&scanned++<4096&&(e=readdir(d))){
   int kind=MEDIA_NONE;
   int fd=media_open_fd(dir,e->d_name,&kind);
   if(fd<0)continue;
   close(fd);
   bool dup_name=false;
   for(unsigned i=0;i<*count;i++)
     if(!strcmp(films[i].name,e->d_name)){dup_name=true;break;}
   if(dup_name)continue;
   films[*count].dir_idx=dir_idx;
   films[*count].kind=kind;
   snprintf(films[*count].name,sizeof films[0].name,"%s",e->d_name);
   (*count)++;
 }
 closedir(d);
}

static unsigned films_scan(const int dir_fds[2]){
 unsigned count=0;
 scan_media_dir(dir_fds[0],0,&count);
 scan_media_dir(dir_fds[1],1,&count);
 qsort(films,count,sizeof films[0],film_compare);
 return count;
}

static int film_sidecar(int dir,const char *clip,const char *suffix,off_t max){
 const char *dot=strrchr(clip,'.');
 size_t stem=dot?(size_t)(dot-clip):strlen(clip);
 char name[FILM_NAME+1];
 if(stem+strlen(suffix)>=sizeof name)return -1;
 snprintf(name,sizeof name,"%.*s%s",(int)stem,clip,suffix);
 return film_file(dir,name,max);
}

static void read_cues(int dir,const char *clip){
 cue_count=0;
 int fd=film_sidecar(dir,clip,".srt",256*1024);
 if(fd<0)return;
 FILE *f=fdopen(fd,"r");if(!f){close(fd);return;}
 char line[256];
 while(cue_count<CUES&&fgets(line,sizeof line,f)){
  int h,m,s,t,H,M,S,T;
  if(sscanf(line,"%2d:%2d:%2d,%3d --> %2d:%2d:%2d,%3d",&h,&m,&s,&t,&H,&M,&S,&T)!=8)continue;
  Cue *q=captions+cue_count; *q=(Cue){0};
  q->first=((h*60+m)*60+s)*1000+t;q->end=((H*60+M)*60+S)*1000+T;
  int row=0;
  while(fgets(line,sizeof line,f)){
   line[strcspn(line,"\r\n")]=0;if(!line[0])break;
   if(row<2)snprintf(q->text[row++],192,"%.191s",line);
  }
  if(row&&q->first>=0&&q->end>q->first)cue_count++;
 }
 fclose(f);
}

static void sub_line(const char *text,int y){
 static const char *polish="ąćęłńóśźżĄĆĘŁŃÓŚŹŻ",*base="ACELNOSZZACELNOSZZ";
 char letters[51]={0};int mark[50],n=0;
 for(const unsigned char *p=(const unsigned char*)text;*p&&n<50;){
  mark[n]=-1;
  if(*p<128)letters[n]=(char)*p++;
  else{
   letters[n]='?';
   if(p[1])for(int j=0;j<18;j++)if(!memcmp(p,polish+2*j,2)){letters[n]=base[j];mark[n]=j%9;break;}
   p++;while((*p&192)==128)p++;
  }
  n++;
 }
 int k=n<=25?2:1,x=160-3*k*n;
 glyph_text(x,y,letters,k,skin->ink);
 for(int j=0;j<n;j++,x+=6*k)if(mark[j]>=0){
  int a=mark[j];
  if(a==0||a==2){rect(x+3*k,y+7*k,k,k,skin->ink);rect(x+3*k,y+8*k,2*k,k,skin->ink);}
  else if(a==3){rect(x,y+3*k,2*k,k,skin->ink);rect(x+2*k,y+2*k,k,k,skin->ink);}
  else{rect(x+2*k,y-k,k,k,skin->ink);rect(x+(a==8?2:3)*k,y-2*k,k,k,skin->ink);}
 }
}

static void film_title(char *out,size_t cap,const char *name){
 const char *dot=strrchr(name,'.');
 size_t len=dot?(size_t)(dot-name):strlen(name);
 snprintf(out,cap,"%.*s",(int)len,name);
 if(len>=cap&&cap>4)memcpy(out+cap-4,"...",3);
}

static void media_ext_badge(char out[6],const char *name){
 const char *dot=strrchr(name,'.');
 if(!dot){out[0]=0;return;}
 dot++;
 if(!strcasecmp(dot,"rgb565")){snprintf(out,6,"RGB");return;}
 snprintf(out,6,"%.4s",dot);
}

static void format_ms(char out[12],int64_t ms){
 if(ms<0)ms=0;
 unsigned sec=(unsigned)(ms/1000);
 snprintf(out,12,"%02u:%02u",sec/60,sec%60);
}

static uint32_t dim_grey(uint32_t fg,uint32_t bg){
 uint32_t r=(((fg>>16)&255)*5+((bg>>16)&255)*3)>>3;
 uint32_t g=(((fg>>8)&255)*5+((bg>>8)&255)*3)>>3;
 uint32_t b=((fg&255)*5+(bg&255)*3)>>3;
 return (r<<16)|(g<<8)|b;
}

static void player_list(unsigned count,unsigned selected,bool media_error){
 rect(0,0,320,240,skin->bg);
 rect(0,0,320,42,skin->block);
 glyph_text(12,10,"PLAYER",3,skin->ink);
 glyph_text(13,33,"VIDEO AND AUDIO LIBRARY",1,skin->accent);
 unsigned first=selected/FILM_ROWS*FILM_ROWS;
 for(unsigned row=0;row<FILM_ROWS&&first+row<count;row++){
   unsigned item=first+row;int y=48+(int)row*21;
   bool on=item==selected;
   rect(8,y,304,18,on?skin->accent:skin->block);
   rect(12,y+4,3,10,on?skin->bg:skin->accent);
   char title[40],badge[6];
   film_title(title,sizeof title,films[item].name);
   media_ext_badge(badge,films[item].name);
   glyph_text(20,y+5,title,1,on?skin->bg:skin->ink);
   if(badge[0])glyph_text(306-(int)strlen(badge)*6,y+5,badge,1,on?skin->bg:skin->alt);
 }
 if(!count)center(104,"NO VALID MEDIA FILES",2,skin->ink);
 char idx[32];snprintf(idx,sizeof idx,"%u / %u",count?selected+1:0,count);
 center(201,media_error?"COULD NOT OPEN OR READ MEDIA":idx,1,skin->accent);
 rect(0,216,320,24,skin->block);rect(0,216,320,1,skin->accent);
 center(221,count?"DATA / PLAY: OPEN   K2: BRIGHTNESS   B3: EXIT":"K2: BRIGHTNESS   B3: EXIT",1,skin->ink);
 center(231,"FILES + .SRT PUT INTO SD:/PLAYER/",1,dim_grey(skin->muted,skin->bg));
}

static void blit_rgb565_scaled(const uint16_t *rgb,unsigned mode){
 int top=mode==0?20:mode==1?30:0,height=mode==2?240:180;
 rect(0,0,320,top,mode?0:skin->bg);
 rect(0,top+height,320,240-top-height,mode?0:skin->bg);
 for(int y=0;y<height;y++){
   const uint16_t *row=rgb+(y*180/height)*320;
   uint32_t *dst=hw_fb+(top+y)*hw_stride;
   for(int x=0;x<320;x++){
     unsigned v=row[x];dst[x]=((v&0xf800)<<8)|((v&0x7e0)<<5)|((v&31)<<3);
   }
 }
}

static void blit_rgb565_direct(const uint16_t *rgb,unsigned mode){
 int top=mode==0?20:0, height=mode==0?180:240;
 if(mode==0){rect(0,0,320,20,skin->bg);rect(0,200,320,40,skin->bg);}
 for(int y=top;y<top+height;y++){
   const uint16_t *row=rgb+y*320;
   uint32_t *dst=hw_fb+y*hw_stride;
   for(int x=0;x<320;x++){
     unsigned v=row[x];dst[x]=((v&0xf800)<<8)|((v&0x7e0)<<5)|((v&31)<<3);
   }
 }
}

static unsigned player_rate(int kind){return kind>=2?PLAYER_FF_RATE:48000;}
static int64_t player_pos_pcm(int kind,int64_t pos){
 return kind>=2?player_ff_pcm_position(pos):player_pcm_position(pos);
}
static bool player_audio_start(int kind,bool has_sound,int vol,const char *report){
 if(!has_sound||emu_audio_open(player_rate(kind))!=0)return false;
 if(report)emu_audio_diag_start(report,"player");
 emu_audio_seed_volume(vol<0?0:(unsigned)vol);
 return true;
}

static int cinema(const char *path,bool dual_root){
 struct rlimit mem={256*1024*1024,256*1024*1024};
 if(setrlimit(RLIMIT_AS,&mem))return 2;
 char dirs[2][PATH_MAX];
 int dir_fds[2]={-1,-1};
 if(dual_root){
   snprintf(dirs[0],sizeof dirs[0],"%s/player",path);
   dir_fds[0]=open(dirs[0],O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
   /* Standalone Antonio Player scans ONLY SD:/player, not legacy cinema. */
 }else{
   snprintf(dirs[0],sizeof dirs[0],"%s",path);
   dir_fds[0]=open(dirs[0],O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
 }
 unsigned count=films_scan(dir_fds),selected=0,mode=0,vis_mode=1;
 const char *state_dir=getenv("EMUPLER_STATE_DIR");
 char vis_path[256]="";
 if(state_dir&&state_dir[0])snprintf(vis_path,sizeof vis_path,"%s/player-vis",state_dir);
 FILE *vf=vis_path[0]?fopen(vis_path,"r"):NULL;
 if(vf){unsigned v=1;if(fscanf(vf,"%u",&v)==1&&v<4)vis_mode=v;fclose(vf);}
 int active_kind=MEDIA_NONE;
 int video=-1,sound=-1,frames=0;
 int64_t duration_ms=0;
 static PlayerMedia ff;
 static uint16_t rgb[320*180];
 static int16_t vis_win[VIS_WINDOW][2];
 int16_t samples[1024*2];
 memset(&ff,0,sizeof ff);ff.vstream=ff.astream=-1;
 skin=&themes[emu_theme_index(getenv("EMUPLER_THEME"))];
 midi=surface();
 if(midi<0||hw_screen_open()<0){
   hw_midi_close(midi);
   if(dir_fds[0]>=0)close(dir_fds[0]);
   if(dir_fds[1]>=0)close(dir_fds[1]);
   return 3;
 }
 hw_install_stop_signals(finish);
 int vol=emu_main_volume_snapshot(midi);
 power_init(&rear);
 const char*bl_state=getenv("EMUPLER_STATE_DIR");
 if(bl_state&&bl_state[0])(void)bl_capture(EMU_BL_CLASS,bl_state);
 backlight=bl_begin(EMU_BL_CLASS,bl_state);
 bool playing=false,cc=true,pcm=false,redraw=true,seek_tail=false,seek_pending=false,media_error=false;
 bool seek_error=false,end_reached=false,end_before_seek=false;
 int64_t seek_origin_pos=0;
 int64_t screen_retry_at=0;
 int last=-1,last_k1=-1,last_k3=-1;int64_t pos=0,queued=0,anchor=0,pcm_restart_at=0,vis_draw_at=0,seek_commit_at=0,fps_at=0,led_at=0;
 unsigned fps_frames=0,fps_val=0,led_lvl_l=0,led_lvl_r=0;
 unsigned led_peak_l=0,led_peak_r=0,led_cnt=0;
 uint64_t led_sum_l=0,led_sum_r=0,led_bass_sum=0,led_high_sum=0;
 int led_lp=0;
 const char *report=getenv("EMUPLER_QA_AUDIO")?"/run/emupler-sd-qa/state/cinema-audio":NULL;
 unsigned status=0,key=0,have=0;
 DeckLights lamps={0};
 unsigned prev_keys_sig=~0u;unsigned char prev_mleft=0xff,prev_mright=0xff;
 static const char *const vis_names[]={"WAVEFORM","SPECTRUM","STEREO X/Y","MINIMAL"};
 while(active&&!hw_screen_failed&&rear.menu!=2){
  int64_t now=now_ms();
  bool has_vid=(active_kind==MEDIA_RGB565)||(active_kind>=2&&ff.has_video);
  bool has_snd=(active_kind==MEDIA_RGB565&&sound>=0)||(active_kind>=2&&ff.has_audio);
  deck_light_send(midi,&lamps);
  unsigned keys_sig=(active_kind!=MEDIA_NONE?1u:0u)|(has_vid?2u:0u)|(count>FILM_ROWS?4u:0u)|(rear.menu?8u:0u);
  unsigned char mleft=prev_mleft==0xff?0:prev_mleft,mright=prev_mright==0xff?0:prev_mright;
  if(active_kind==MEDIA_NONE||has_vid||!playing||rear.menu){
   led_lvl_l=led_lvl_r=0;mleft=0;mright=0;
   led_peak_l=led_peak_r=0;led_cnt=0;
   led_sum_l=led_sum_r=led_bass_sum=led_high_sum=0;led_lp=0;
  }else if(now>=led_at){
   led_at=now+45;
   unsigned nl=led_lvl_l?led_lvl_l-1:0,nr=led_lvl_r?led_lvl_r-1:0;
   if(led_cnt>0){
    if(vis_mode==2){
     /* STEREO X/Y: floating level dot driven by true Left / Right RMS loudness */
     static const unsigned rth[5]={700,2200,5000,9500,16000};
     unsigned al=(unsigned)(led_sum_l/led_cnt),ar=(unsigned)(led_sum_r/led_cnt);
     nl=0;nr=0;
     while(nl<5&&al>=rth[nl])nl++;
     while(nr<5&&ar>=rth[nr])nr++;
     if(nl<led_lvl_l&&led_lvl_l>0)nl=led_lvl_l-1;
     if(nr<led_lvl_r&&led_lvl_r>0)nr=led_lvl_r-1;
    }else{
     /* WAVEFORM (0), SPECTRUM (1), MINIMAL (3): Bass (<250 Hz) Left vs Mid/Treble Right */
     static const unsigned lth[5]={700,2200,5000,9500,16000};
     static const unsigned hth[5]={250,900,2200,4500,8500};
     unsigned avg_l=(unsigned)(led_bass_sum/led_cnt),avg_h=(unsigned)(led_high_sum/led_cnt);
     nl=0;nr=0;
     while(nl<5&&avg_l>=lth[nl])nl++;
     while(nr<5&&avg_h>=hth[nr])nr++;
     if(nl<led_lvl_l&&led_lvl_l>0)nl=led_lvl_l-1;
     if(nr<led_lvl_r&&led_lvl_r>0)nr=led_lvl_r-1;
    }
    led_peak_l=led_peak_r=0;led_cnt=0;
    led_sum_l=led_sum_r=led_bass_sum=led_high_sum=0;
   }
   led_lvl_l=nl;led_lvl_r=nr;
   unsigned bar_l=(1u<<led_lvl_l)-1u,bar_r=(1u<<led_lvl_r)-1u;
   unsigned inv_l=led_lvl_l?(31u&~(31u>>led_lvl_l)):0u;
   unsigned inv_r=led_lvl_r?(31u&~(31u>>led_lvl_r)):0u;
   if(vis_mode==0){
    /* WAVEFORM: both columns upside-down (top-down Bass Left + top-down Treble Right) */
    mleft=(unsigned char)inv_l;mright=(unsigned char)inv_r;
   }else if(vis_mode==1){
    /* SPECTRUM: bottom-up Bass (Left) + bottom-up Treble (Right) */
    mleft=(unsigned char)bar_l;mright=(unsigned char)bar_r;
   }else if(vis_mode==2){
    /* STEREO X/Y: single floating RMS dot per channel */
    mleft=(unsigned char)(led_lvl_l?1u<<(led_lvl_l-1u):0u);
    mright=(unsigned char)(led_lvl_r?1u<<(led_lvl_r-1u):0u);
   }else{
    /* MINIMAL: bottom-up Left (Bass) + top-down Right (Treble) */
    mleft=(unsigned char)bar_l;mright=(unsigned char)inv_r;
   }
  }
  if(lamps.sent==lamps.len){
   if(keys_sig!=prev_keys_sig){
    unsigned char keys[128]={0};
    keys[14]=keys[82]=8;
    if(active_kind!=MEDIA_NONE){keys[81]=keys[13]=8;if(has_vid)keys[12]=8;}
    else if(count>FILM_ROWS)keys[35]=8;
    lamps.meters[0]=lamps.meters[1]=0;
    deck_light_frame(&lamps,LIGHT_OFF,false,keys,0);
    if(lamps.len+6<=sizeof lamps.bytes){
      deck_cc(lamps.bytes+lamps.len,83,mleft);lamps.len+=3;
      deck_cc(lamps.bytes+lamps.len,84,mright);lamps.len+=3;
    }
    prev_keys_sig=keys_sig;prev_mleft=mleft;prev_mright=mright;
    deck_light_send(midi,&lamps);
   }else if(mleft!=prev_mleft||mright!=prev_mright){
    lamps.sent=0;lamps.len=0;
    deck_cc(lamps.bytes,83,mleft);lamps.len+=3;
    deck_cc(lamps.bytes+3,84,mright);lamps.len+=3;
    prev_mleft=mleft;prev_mright=mright;
    deck_light_send(midi,&lamps);
   }
  }
  bl_tick(&backlight,now);
  if(player_seek_due(seek_pending,seek_commit_at,now)){
   player_seek_cancel(&seek_pending,&seek_commit_at);
   if(active_kind>=2){
     bool sought=player_ff_seek(&ff,pos);
     player_seek_commit_result(sought,ff.seek_tail_proven,ff.seek_tail_ms,
       seek_origin_pos,end_before_seek,&playing,&seek_error,&end_reached,&pos,&duration_ms);
     if(end_reached&&!seek_error)seek_tail=false;
     /* avformat seek/preview can block. Its compute time is not playback
      * time; restart the presentation clock from the completed seek. */
     now=now_ms();anchor=now-pos;queued=player_pos_pcm(active_kind,pos);
     pcm_restart_at=playing&&has_snd?now+35:0;
   }
   redraw=true;
  }
  if(power_poll(&rear,now)){playing=false;redraw=true;}
  if(playing&&!seek_pending&&!pcm_restart_at){
   pos=now-anchor;if(pos<0)pos=0;
   if(active_kind==MEDIA_RGB565){
     if(pos*15>=frames*1000){playing=false;pos=seek_tail?player_seek_position(duration_ms,127):0;seek_tail=false;redraw=true;}
   }else if(active_kind>=2){
     /* Container duration is advisory. Drain the decoder and queued audio
      * to their real endpoint, retaining the final image at natural EOF. */
     int64_t media_end=ff.has_audio?ff.audio_end_ms:0;
     int64_t drain_end=ff.has_audio?queued*1000/PLAYER_FF_RATE:0;
     if(ff.has_video&&ff.video_end_ms>media_end)media_end=ff.video_end_ms;
     if(player_drained_end(ff.eof,(unsigned)ff.pcm_count,pos,media_end,drain_end,pcm&&ff.has_audio)){
       playing=false;pos=media_end;seek_tail=false;end_reached=true;redraw=true;
     }
   }
  }
  if(!playing){
   pcm_restart_at=0;
   if(pcm){emu_audio_close();pcm=false;}
  }else if(!seek_pending&&pcm_restart_at&&now>=pcm_restart_at){
   pcm_restart_at=0;
   pcm=player_audio_start(active_kind,has_snd,vol,report);
   queued=player_pos_pcm(active_kind,pos);anchor=now-pos;
   redraw=true;
  }
  if(active_kind>=2&&playing&&!seek_pending&&!pcm_restart_at){
   player_ff_pump(&ff,pos);
   if(pcm)emu_audio_route_tick(now);
   if(has_snd){
     const int64_t pcm_pos=player_ff_pcm_position(pos);
     /* Scheduling may catch up after a delayed loop, but never advance
      * the drain deadline once no decoded audio remains. */
     if(ff.pcm_count&&queued<pcm_pos-PLAYER_FF_RATE/20)queued=pcm_pos;
     while(queued<pcm_pos+PLAYER_FF_RATE*30/1000){
       size_t n=player_ff_pop_pcm(&ff,samples,1024,vis_win,VIS_WINDOW);
       if(!n){player_ff_pump(&ff,pos);n=player_ff_pop_pcm(&ff,samples,1024,vis_win,VIS_WINDOW);}
       if(!n)break;
       if(pcm)emu_audio_batch(samples,n);
       if(!has_vid){
        for(size_t si=0;si<n;si++){
         int l=samples[si*2],r=samples[si*2+1];
         unsigned al=(unsigned)(l<0?-l:l),ar=(unsigned)(r<0?-r:r);
         if(al>led_peak_l)led_peak_l=al;
         if(ar>led_peak_r)led_peak_r=ar;
         led_sum_l+=al;led_sum_r+=ar;
         int mono=(l+r)/2;
         led_lp=(led_lp*31+mono)/32;
         int hp=mono-led_lp;
         led_bass_sum+=(unsigned)(led_lp<0?-led_lp:led_lp);
         led_high_sum+=(unsigned)(hp<0?-hp:hp);
        }
        led_cnt+=(unsigned)n;
       }
       queued+=(int64_t)n;
     }
   }
   if(!has_vid&&vis_mode<3&&now>=vis_draw_at){vis_draw_at=now+45;redraw=true;}
  }else if(active_kind==MEDIA_RGB565&&playing&&pcm){
   emu_audio_route_tick(now);
   if(queued<player_pcm_position(pos)-2400)queued=player_pcm_position(pos);
   while(queued<player_pcm_position(pos)+1440){
    ssize_t n=film_read_at(sound,samples,960*4,(off_t)queued*4);
    if(n<0||(n%4)!=0){
     playing=false;emu_audio_close();pcm=false;
     close(video);video=-1;close(sound);sound=-1;active_kind=MEDIA_NONE;
     player_seek_cancel(&seek_pending,&seek_commit_at);pcm_restart_at=0;
     media_error=true;redraw=true;break;
    }
    if(!n){emu_audio_close();pcm=false;break;}
    emu_audio_batch(samples,(size_t)n/4);queued+=(int)n/4;
   }
  }
  if(active_kind>=2&&ff.io_error){
   playing=false;if(pcm){emu_audio_close();pcm=false;}
   player_ff_close(&ff);active_kind=MEDIA_NONE;player_seek_cancel(&seek_pending,&seek_commit_at);pcm_restart_at=0;media_error=true;redraw=true;
  }
  int frame=active_kind==MEDIA_RGB565?(int)(pos*15/1000):0;
  bool ff_video_tick=(active_kind>=2&&ff.has_video&&ff.frame_dirty);
  if((active_kind==MEDIA_RGB565&&last!=frame)||ff_video_tick){
   fps_frames++;
   if(!fps_at){fps_at=now;fps_frames=0;}
   else if(now>=fps_at+1000){fps_val=fps_frames;fps_frames=0;fps_at=now;}
  }
  if(hw_screen_retry_pending&&now>=screen_retry_at)redraw=true;
  if(redraw||(active_kind==MEDIA_RGB565&&last!=frame)||ff_video_tick){
   if(active_kind==MEDIA_RGB565&&last!=frame&&film_read_at(video,rgb,sizeof rgb,(off_t)frame*FILM_FRAME)!=(ssize_t)sizeof rgb){
     playing=false;if(pcm){emu_audio_close();pcm=false;}
     close(video);video=-1;if(sound>=0){close(sound);sound=-1;}active_kind=MEDIA_NONE;
     player_seek_cancel(&seek_pending,&seek_commit_at);pcm_restart_at=0;media_error=true;
   }
   redraw=false;
   if(active_kind==MEDIA_NONE){
     player_list(count,selected,media_error);
   }else if(has_vid){
     if(active_kind==MEDIA_RGB565){last=frame;blit_rgb565_scaled(rgb,mode);}
     else{
      ff.frame_dirty=false;
      /* A seek may not have supplied a new frame yet. Do not copy stale
       * pixels from the previous decoder timeline into even a paused view. */
      if(ff.frame_ready&&!seek_pending&&!seek_error)blit_rgb565_direct(ff.video_rgb,mode);
      else{
       rect(0,0,320,240,skin->bg);
       center(113,seek_error?"SEEK FAIL":seek_pending||playing?"SEEKING":"NO FRAME YET",2,skin->ink);
      }
     }
     if(!mode){
      rect(0,0,320,20,skin->block);
      char title[40];film_title(title,sizeof title,films[selected].name);
      title[39]=0;glyph_text(10,7,title,1,skin->ink);
      glyph_text(254,7,seek_error?"SEEK FAIL":seek_pending?"SEEKING":end_reached?"ENDED":playing?(pcm||pcm_restart_at?"PLAYING":"SILENT"):"PAUSED",1,skin->accent);
      rect(0,200,320,40,skin->block);
      if(cc)for(unsigned j=0;j<cue_count;j++){
       Cue *q=&captions[j];if(pos<q->first||pos>=q->end)continue;
       if(q->text[1][0]){sub_line(q->text[0],182);sub_line(q->text[1],202);}
       else sub_line(q->text[0],202);
       break;
      }
      char c0[12],c1[12],tbuf[40];format_ms(c0,pos);
      if(active_kind==MEDIA_RGB565||ff.duration_known)format_ms(c1,duration_ms);
      else snprintf(c1,sizeof c1,"--:--");
      int c0_w=duration_ms>=6000000?6:5;
      int tx=(320-(c0_w+3+(int)strlen(c1)+8)*6)/2;if(tx<4)tx=4;
      snprintf(tbuf,sizeof tbuf,"%*s / %s  %2u FPS",c0_w,c0,c1,fps_val);
      if(!cc||!cue_count)glyph_text(tx,209,tbuf,1,skin->muted);
      rect(0,220,320,1,skin->accent);
      center(224,playing?"PLAY/DATA: PAUSE   STOP: REWIND   B3: BACK":"PLAY/DATA: START   STOP: REWIND   B3: BACK",1,skin->ink);
      if(active_kind==MEDIA_RGB565||ff.duration_known)
       center(233,cc?"B1 SUBS ON   B2 SCREEN   K1 SEEK   K3 SKIN":"B1 SUBS OFF  B2 SCREEN   K1 SEEK   K3 SKIN",1,skin->muted);
      else center(233,cc?"B1 SUBS ON  B2 SCREEN  K3 SKIN":"B1 SUBS OFF B2 SCREEN  K3 SKIN",1,skin->muted);
     }
   }else{
     /* Audio-only playback with live Studio visualizers (B2 cycles WAVEFORM/SPECTRUM/STEREO X/Y/MINIMAL). */
     rect(0,0,320,240,skin->bg);
     rect(0,0,320,24,skin->block);
     char title[40],c0[12],c1[12],tline[48],hint[54];
     film_title(title,sizeof title,films[selected].name);
     glyph_text(12,8,title,1,skin->ink);
     glyph_text(254,8,seek_error?"SEEK FAIL":seek_pending?"SEEKING":end_reached?"ENDED":playing?"PLAYING":"PAUSED",1,skin->accent);
     rect(12,30,296,15,skin->block);rect(12,30,78,15,skin->accent);
     glyph_text(17,34,vis_names[vis_mode],1,skin->bg);
     glyph_text(304-(int)strlen(ff.info)*6,34,ff.info,1,skin->muted);
     if(vis_mode<3){
       studio_draw_visualizer(12,52,296,114,vis_win,VIS_WINDOW,VIS_BANDS,vis_mode,skin,rect,edge_line);
     }else{
       rect(12,52,296,114,skin->block);
       center(88,title,1,skin->ink);
       center(106,ff.info,1,skin->accent);
       center(126,"B2: SHOW VISUALIZER",1,skin->muted);
     }
     format_ms(c0,pos);if(ff.duration_known)format_ms(c1,duration_ms);else snprintf(c1,sizeof c1,"--:--");
     snprintf(tline,sizeof tline,"%s / %s",c0,c1);
     center(176,tline,1,skin->ink);
     rect(12,190,296,6,skin->block);
     if(ff.duration_known&&duration_ms>0){
       int w=(int)((int64_t)296*pos/duration_ms);if(w>296)w=296;if(w<0)w=0;
       rect(12,190,w,6,skin->accent);
     }
     rect(0,216,320,24,skin->block);rect(0,216,320,1,skin->accent);
     center(221,playing?"PLAY/DATA: PAUSE   STOP: REWIND   B3: BACK":"PLAY/DATA: START   STOP: REWIND   B3: BACK",1,skin->ink);
     snprintf(hint,sizeof hint,ff.duration_known?"B2: %s   K1: SEEK   K3: SKIN":"B2: %s   K3: SKIN",vis_names[vis_mode]);
     center(231,hint,1,skin->muted);
   }
   if(rear.menu)power_paint(hw_fb,hw_stride,rear.menu,rear.choose,skin);
   /* The LCD may transiently decline a flush. Keep rendering, but limit
    * retries to the Selector cadence, even while video frames arrive. */
   if(!hw_screen_retry_pending||now>=screen_retry_at){
    hw_screen_flush(0,0,320,240);
    screen_retry_at=hw_screen_retry_pending?now+64:0;
   }
  }
  struct pollfd pfd={.fd=midi,.events=POLLIN};
  int ready=poll(&pfd,1,playing?15:40);
  if(ready<0&&errno==EINTR)continue;
  if(ready<0||(pfd.revents&(POLLERR|POLLNVAL|POLLHUP)))break;
  if(ready==0||!(pfd.revents&POLLIN))continue;
  unsigned char buf[128];ssize_t n=read(midi,buf,sizeof buf);
  if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
  if(n<=0)break;
  for(ssize_t i=0;i<n;i++){
   unsigned b=buf[i];
   if(b>=248)continue;
   if(b&128){status=b;have=0;continue;}
   if(status!=176&&status!=144&&status!=128)continue;
   if(!have){key=b;have=1;continue;}
   have=0;
   if(status==176&&key==19){vol=b;emu_audio_set_volume(b);continue;}
   if(status==176&&key==EMU_LCD_CC){bl_knob(&backlight,b);continue;}
   /* Track SHIFT release before modal dispatch; the standalone Player
      * never opens the inherited EMUPLER About screen. */
   if(player_shift_event(&shift,status,key,b))continue;
   /* Always observe K1's position, including in the library/modal; only
    * deliberate cumulative movement while media is active triggers seek. */
   const bool k1_event=status==176&&key==16;
   const bool k1_move=k1_event&&player_abs_changed(&last_k1,b);
   if(rear.menu){power_key(&rear,status,key,b);redraw=true;continue;}
   if(status==128)continue;
   if(status==176&&key==18){
     if(player_abs_changed(&last_k3,b)){
       unsigned next=studio_k3(k3_zone,b);
       if(next!=k3_zone&&next<THEME_COUNT){k3_zone=next;skin=&themes[k3_zone];redraw=true;}
     }
     continue;
   }
   if(active_kind==MEDIA_NONE){
     if(status==176&&key==100&&b&&count){selected=(selected+count+(b<=64?1u:count-1u))%count;media_error=false;redraw=true;}
     if(status!=144||!b)continue;
     if(key==14){done=true;active=0;}
     if(key==35&&count>FILM_ROWS){
       selected=((selected/FILM_ROWS+1)%((count+FILM_ROWS-1)/FILM_ROWS))*FILM_ROWS;redraw=true;
     }
     if(key==82||key==111){
       if(count){media_error=false;
        const PlayerEntry *ent=&films[selected];
        int d_fd=dir_fds[ent->dir_idx];
        if(ent->kind==MEDIA_RGB565){
          video=film_open(d_fd,ent->name);
          frames=film_frames(video);
          if(video>=0&&frames>0){
           sound=film_sidecar(d_fd,ent->name,".pcm",(off_t)FILM_MAX*12800);
           duration_ms=((int64_t)frames*1000+14)/15;
           read_cues(d_fd,ent->name);active_kind=MEDIA_RGB565;
          }
        }else{
          /* Open and validate a regular, non-symlink file again at selection.
             FFmpeg receives its already validated fd, never an arbitrary path. */
          int media_kind=MEDIA_NONE,mediafd=media_open_fd(d_fd,ent->name,&media_kind);
          if(mediafd>=0&&media_kind==ent->kind){
           if(player_ff_open(&ff,mediafd,mode)){
             duration_ms=ff.duration_ms;
             if(ff.has_video)read_cues(d_fd,ent->name);else cue_count=0;
             active_kind=ff.has_video?MEDIA_VIDEO:MEDIA_AUDIO;
             memset(vis_win,0,sizeof vis_win);
             player_ff_pump(&ff,0);
           }
          }
          if(mediafd>=0)close(mediafd);
        }
        if(active_kind!=MEDIA_NONE){
         playing=false;pos=0;last=-1;queued=0;seek_tail=false;seek_error=false;end_reached=false;
         has_vid=(active_kind==MEDIA_RGB565)||(active_kind>=2&&ff.has_video);
         has_snd=(active_kind==MEDIA_RGB565&&sound>=0)||(active_kind>=2&&ff.has_audio);
         pcm=false;redraw=true;
        }else{media_error=true;redraw=true;}
       }
     }
     continue;
   }
   if(k1_event){
     if(!k1_move||(active_kind>=2&&!ff.duration_known))continue;
     int64_t target=player_seek_position(duration_ms,b);
     if(playing||target!=pos){
       if(pcm){emu_audio_close();pcm=false;}
       const int64_t seek_at=now_ms();
       if(active_kind>=2&&!seek_pending){seek_origin_pos=pos;end_before_seek=end_reached;}
       seek_error=false;end_reached=false;pos=target;anchor=seek_at-pos;queued=player_pos_pcm(active_kind,pos);
       seek_tail=b==127;
       if(active_kind>=2){
         seek_pending=true;seek_commit_at=seek_at+500;pcm_restart_at=0;
       }else{
         pcm_restart_at=playing&&has_snd?seek_at+35:0;
       }
       redraw=true;
     }
     continue;
   }
   if(status!=144||!b)continue;
   if(key==14){
     playing=false;if(pcm){emu_audio_close();pcm=false;}
     if(active_kind==MEDIA_RGB565){close(video);video=-1;if(sound>=0){close(sound);sound=-1;}}
     else if(active_kind>=2)player_ff_close(&ff);
     active_kind=MEDIA_NONE;player_seek_cancel(&seek_pending,&seek_commit_at);pcm_restart_at=0;media_error=false;
   }
   if(key==12&&has_vid&&mode==0)cc=!cc;
   if(key==13){
     if(has_vid){mode=(mode+1)%3;if(active_kind>=2)player_ff_set_mode(&ff,mode);}
     else{
       vis_mode=(vis_mode+1)%4;
       if(vis_path[0]){FILE *wf=fopen(vis_path,"w");if(wf){fprintf(wf,"%u\n",vis_mode);fclose(wf);}}
     }
   }
   if(key==81){
     playing=false;seek_tail=false;pcm_restart_at=0;
     if(seek_pending){pos=seek_origin_pos;end_reached=end_before_seek;}
     player_seek_cancel(&seek_pending,&seek_commit_at);
     if(active_kind>=2&&!player_ff_seek(&ff,0))seek_error=true;
     else{pos=0;seek_error=false;end_reached=false;}
   }
   if(key==82||key==111){
    playing=!playing;
    /* PLAY/PAUSE may arrive before the seek debounce expires: commit the
     * latest target before changing PCM state; never execute it twice. */
    if(seek_pending){
     player_seek_cancel(&seek_pending,&seek_commit_at);
     bool sought=active_kind<2||player_ff_seek(&ff,pos);
     player_seek_commit_result(sought,active_kind>=2&&ff.seek_tail_proven,ff.seek_tail_ms,
       seek_origin_pos,end_before_seek,&playing,&seek_error,&end_reached,&pos,&duration_ms);
     if(end_reached&&!seek_error)seek_tail=false;
     pcm_restart_at=0;queued=player_pos_pcm(active_kind,pos);anchor=now_ms()-pos;
    }
    if(playing){
     if(pcm){emu_audio_close();pcm=false;}
     bool restart=active_kind==MEDIA_RGB565?pos>=player_seek_position(duration_ms,127):end_reached;
     if(active_kind>=2&&(restart||seek_error)){
      int64_t target=restart?0:pos;
      if(!player_ff_seek(&ff,target)){
       playing=false;seek_error=true;pcm_restart_at=0;redraw=true;continue;
      }
     }
     if(restart){pos=0;seek_tail=false;}
     end_reached=false;seek_error=false;pcm_restart_at=0;
     pcm=player_audio_start(active_kind,has_snd,vol,report);
     queued=player_pos_pcm(active_kind,pos);anchor=now_ms()-pos;
    }
   }
   redraw=true;
  }
 }
 /* The confirmed rear-power state exits the event loop immediately.
  * Paint its final notice before releasing the framebuffer. A busy LCD
  * gets the same bounded 64 ms retry as normal playback; cleanup and the
  * parent-return code are never postponed indefinitely by a bad screen. */
 if(rear.menu==2&&!hw_screen_failed){
   power_paint(hw_fb,hw_stride,2,rear.choose,skin);
   for(unsigned tries=0;tries<9&&!hw_screen_failed;tries++){
     if(hw_screen_retry_pending){
       struct timespec delay={.tv_sec=0,.tv_nsec=64000000};
       (void)nanosleep(&delay,NULL);
     }
     hw_screen_flush(0,0,320,240);
     if(!hw_screen_retry_pending)break;
   }
 }
 if(pcm)emu_audio_close();
 if(done&&!hw_screen_failed&&k3_zone<THEME_COUNT){
   const char *report_skin=getenv("EMUPLER_REPORT_SKIN");
   if(report_skin&&!strcmp(report_skin,"1"))printf("skin=%u\n",k3_zone);
 }
 deck_light_blank(midi,&lamps);power_done(&rear);hw_screen_close();hw_midi_close(midi);
 if(dir_fds[0]>=0)close(dir_fds[0]);
 if(dir_fds[1]>=0)close(dir_fds[1]);
 if(video>=0)close(video);
 if(sound>=0)close(sound);
 if(active_kind>=2)player_ff_close(&ff);
 if(bl_state&&bl_state[0]&&bl_number(bl_state,"backlight-snapshot")>=0)(void)bl_restore(EMU_BL_CLASS,bl_state);
 return rear.menu==2?65:hw_screen_failed?4:0;
}
