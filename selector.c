/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "menu.h"
#include "hw.h"
#include "pixel.h"
#include "skins.h"
#include "version.h"
#include "transition.h"
#include "splash-art.inc"
#include "about-qr.inc"
#include "atb_ui.h"
#include "prefs_io.h"
#include "atb_music.h"
#include "audio_pcm.h"
#include "main_volume.h"
#include "deck_lights.h"
#include "remove_mod.h"
#include "visibility.h"
#include "event_flow.h"
#include "power_input.h"
#include "confirm_keys.h"
#if !defined(ATB_RENDER_TEST)&&!defined(ATB_LOOP_TEST)
#include <sound/asound.h>
#endif
#include <sys/ioctl.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#ifndef SELECTOR_TITLE
#define SELECTOR_TITLE "ANTONIO THE BOUNCER"
#endif
static volatile sig_atomic_t active=1;
static void stop(int s){(void)s;active=0;}
static void box(int x,int y,int w,int h,uint32_t c){
 if(!hw_fb)return;
 for(int j=y<0?0:y;j<y+h&&j<240;j++)for(int i=x<0?0:x;i<x+w&&i<320;i++)hw_fb[(size_t)j*hw_stride+i]=c;
}
static void text(int x,int y,int scale,const char*s,uint32_t c){
 for(;*s;s++,x+=6*scale){
  int i=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':*s=='?'?36:-1;
  if(i>=0)for(int r=0;r<7;r++)for(int q=0;q<5;q++)if(glyphs[i][r]&(1<<(4-q)))box(x+q*scale,y+r*scale,scale,scale,c);
  if(*s=='-')box(x+scale,y+3*scale,3*scale,scale,c);
  if(*s=='.')box(x+2*scale,y+6*scale,scale,scale,c);
  if(*s==','){box(x+2*scale,y+5*scale,scale,scale,c);box(x+scale,y+6*scale,scale,scale,c);}
  if(*s==':'){box(x+2*scale,y+2*scale,scale,scale,c);box(x+2*scale,y+5*scale,scale,scale,c);}
  if(*s=='+'){box(x,y+3*scale,5*scale,scale,c);box(x+2*scale,y+scale,scale,5*scale,c);}
  if(*s=='/'){for(int z=0;z<5;z++)box(x+(4-z)*scale,y+(z+1)*scale,scale,scale,c);}
  if(*s=='('||*s==')'){int k=*s=='('?1:3;box(x+k*scale,y+scale,scale,5*scale,c);box(x+2*scale,y,scale,scale,c);box(x+2*scale,y+6*scale,scale,scale,c);}
  if(*s==39)box(x+2*scale,y,scale,2*scale,c);
 }
}
/* Original compact lowercase forms for the Antonio splash lettering. */
static const uint8_t atb_lowercase[26][7]={
 {0,0,14,1,15,17,15},{16,16,30,17,17,17,30},{0,0,14,17,16,17,14},
 {1,1,15,17,17,17,15},{0,0,14,17,31,16,14},{6,9,8,28,8,8,8},
 {0,0,15,17,15,1,14},{16,16,30,17,17,17,17},{4,0,12,4,4,4,14},
 {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
 {0,0,26,21,21,21,21},{0,0,30,17,17,17,17},{0,0,14,17,17,17,14},
 {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
 {0,0,15,16,14,1,30},{8,8,28,8,8,9,6},{0,0,17,17,17,17,15},
 {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
 {0,0,17,17,15,1,14},{0,0,31,2,4,8,31}
};
static void splash_lettering(int x,int y,int scale,const char*s,uint32_t color,int stroke){
 for(;*s;s++,x+=6*scale){
  const uint8_t *g=*s>='a'&&*s<='z'?atb_lowercase[*s-'a']:*s>='A'&&*s<='Z'?glyphs[*s-'A']:*s=='?'?glyphs[36]:NULL;
  if(g)for(int r=0;r<7;r++)for(int q=0;q<5;q++)if(g[r]&(1<<(4-q)))
   box(x+q*scale-stroke,y+r*scale-stroke,scale+2*stroke,scale+2*stroke,color);
  if(*s=='.')box(x+2*scale,y+6*scale,scale,scale,color);
 }
}
static void splash_title(int x,int y,int scale,const char*s){
 splash_lettering(x+2,y+2,scale,s,0x21746d,1);
 splash_lettering(x,y,scale,s,0x160e25,1);
 splash_lettering(x,y,scale,s,0xffecc9,0);
}
static void splash_paint(void){
 for(int y=0;y<240;y++)for(int x=0;x<320;x++){
  unsigned px=atb_splash_rgb565[y*320+x];
  unsigned r=px>>11,g=(px>>5)&63,b=px&31;
  hw_fb[(size_t)y*hw_stride+x]=(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|(b<<3)|(b>>2);
 }
 splash_title(17,24,3,"Antonio");
 splash_title(17,51,2,"The");
 splash_title(17,73,3,"Bouncer");
 box(17,103,39,2,0xd4a75d);
 box(57,103,17,2,0x53c6ae);
 splash_lettering(17,216,1,"OSCILLUNE",0x120f21,1);
 splash_lettering(17,216,1,"OSCILLUNE",0xf4ca82,0);
 hw_screen_flush(0,0,320,240);
}
static long elapsed_ms(struct timespec begin,struct timespec at){
 return (at.tv_sec-begin.tv_sec)*1000L+(at.tv_nsec-begin.tv_nsec)/1000000L;
}
enum screen { HOME, ABOUT, SETTINGS, MANUAL, ERASE_MENU, ERASE_CONFIRM, POWER_CONFIRM };
enum setting { SET_LAYOUT, SET_SKIN, SET_TIMEOUT, SET_MANUAL, SET_COUNT };
struct ui {
 struct prefs saved,draft;
 enum screen screen;
 int cursor,row,edit,manual,skin;
 bool cancelled,shift,b3_down,data_down,save_error;bool show_hidden,hidden_visible[MENU_MAX];bool player_available;enum screen power_return;
 int erase_choice,edit_skin_before;bool confirm_yes;const char *notice;
 long quit_until;
};
static const char*music_label(void){
 switch(atb_music_state()){
  case MUSIC_PLAYING:return "MUSIC ON";
  case MUSIC_STARTING:return "MUSIC START";
  case MUSIC_ERROR:return "AUDIO ERROR";
  default:return "MUSIC OFF";
 }
}
static void softkeys(const struct skin*c,bool shift,const char*a,const char*b,const char*d){
 const char*items[]={a,b,shift?"B3 QUIT":d};
 for(int i=0;i<3;i++){
  int x=12+i*100;box(x,4,96,19,c->normal);
  text(x+4,10,1,items[i],c->ink);
 }
}
/* Adapted from EMUPLER .69 footer badge spacing (3px padding,
 * 4px action gap, 11px height). User requested accent-filled key, dark text
 * including colon and independently readable action text. */
struct footer_action {const char*key,*value;};
static int footer_width(struct footer_action a){return (int)(strlen(a.key)+strlen(a.value))*6+10;}
static void footer_badge(const struct skin*c,int x,int y,struct footer_action a){
 int w=(int)strlen(a.key)*6+6;
 box(x,y,w,11,c->accent);
 text(x+3,y+2,1,a.key,c->bg);
 text(x+w+4,y+2,1,a.value,c->ink);
}
static void footer_row(const struct skin*c,int y,const struct footer_action*a,int count){
 int total=0;for(int i=0;i<count;i++)total+=footer_width(a[i]);
 int gap=count>1?(320-total)/(count+1):0;if(gap>24)gap=24;if(gap<0)gap=0;
 int x=(320-total-gap*(count-1))/2;
 for(int i=0;i<count;i++){footer_badge(c,x,y,a[i]);x+=footer_width(a[i])+gap;}
}
enum { NESTED_MARK_COLOR=0x92deff,HIDDEN_MARK_COLOR=0xffb36b,MARK_INK=0x17263b };
static void row_marker(int x,int y,const char*label,uint32_t color){
 box(x,y,12,11,color);text(x+3,y+2,1,label,MARK_INK);
}
static void marker_legend(int x,int y,const char*label,const char*meaning,uint32_t color,uint32_t ink){
 box(x,y,18,11,color);text(x+3,y+2,1,label,MARK_INK);text(x+22,y+2,1,meaning,ink);
}
/* SampleTERM uses a left Cancel / right Power Off default, confirmed via DATA.
 * Antonio's NO/YES cards keep that order and the same safe default. */
static void confirmation_tiles(const struct skin*c,bool yes){
 const char*labels[]={"NO","YES"};
 for(int i=0;i<2;i++){
  int x=22+150*i;bool selected=(i!=0)==yes;
  box(x,164,126,37,selected?c->selected:c->normal);
  text(x+(126-(int)strlen(labels[i])*12)/2,176,2,labels[i],selected?c->hit:c->ink);
 }
 struct footer_action keys[]={{"+/-:","CHOOSE"},{"DATA:","CONFIRM"},{"B3:","CANCEL"}};
 footer_row(c,220,keys,3);
}
static void paint(const struct menu*m,const struct ui*u,long age){
 struct skin c=atb_theme((unsigned)u->skin);
 box(0,0,320,240,c.bg);
 const char*titles[]={SELECTOR_TITLE,"ABOUT ANTONIO","SETTINGS","MANUAL","REMOVE BOOT ENTRY","CONFIRM REMOVE","REAR POWER"};
 text(12,29,2,titles[u->screen],c.ink);
 const char *version=u->screen==HOME?ATB_VERSION_BASE:ATB_BUILD_VERSION;
 text(308-(int)strlen(version)*6,32,1,version,c.accent);
 char line[64];
 if(u->screen==HOME){
  int page=atb_page_for_cursor(m,u->saved.fixed,u->cursor),first=atb_page_start(m,u->saved.fixed,page);
  int shown=atb_page_size(m,u->saved.fixed,page),maximum=atb_page_size(m,u->saved.fixed,0);
  int step=u->saved.fixed?30:152/maximum;
  int rem=atb_timeout_remaining(u->saved.timeout,u->cancelled,age);
  if(rem>=0)snprintf(line,sizeof line,"PAGE %d/%d  STOCK IN %dS",page+1,atb_page_count(m,u->saved.fixed),rem);
  else snprintf(line,sizeof line,"PAGE %d/%d  MANUAL BOOT",page+1,atb_page_count(m,u->saved.fixed));
  text(12,50,1,line,c.muted);
  text(308-(int)strlen(music_label())*6,50,1,music_label(),c.accent);
  if((unsigned)u->skin==3){
   const uint32_t band[]={0xff9ecf,0xffd8ef,0xf9f2ff,0xd5a3f1,0x927add,0x394776};
   for(int i=0;i<6;i++)box(13+i*49,60,49,2,band[i]);
  }else box(12,60,296,2,c.accent);
  for(int j=0;j<shown;j++){
   int i=first+j,y=64+j*step,selected=i==u->cursor;
   char num[4];snprintf(num,sizeof num,"%d",i+1);
   box(12,y,296,step-3,selected?c.selected:c.normal);
   int scale=step>=19?2:1,ty=y+(step-3-7*scale)/2;
   text(18,ty,scale,num,selected?c.hit:c.muted);
   bool nested=atb_nested(&m->row[i]),hidden=u->hidden_visible[i];
   int max_chars=nested&&hidden?19:(nested||hidden)?20:21;
   int label_scale=strlen(m->row[i].label)>(size_t)max_chars?1:scale;
   int label_y=y+(step-3-7*label_scale)/2;
   text(47,label_y,label_scale,m->row[i].label,
         nested?nested_ink(c,selected):selected?c.hit:c.ink);
   int marker_y=y+(step-3-11)/2;
   if(nested)row_marker(hidden?279:294,marker_y,"N",NESTED_MARK_COLOR);
   if(hidden)row_marker(294,marker_y,"H",HIDDEN_MARK_COLOR);
  }
  struct footer_action keys[]={{"+/-:","PAGE"},{"BANK:","PAGE"},{"STOP:","MUSIC"},{"SAMPLE:",u->player_available?"PLAYER":"OFF"}};
  footer_row(&c,215,keys,4);
  if(u->notice)text(12,231,1,u->notice,c.accent);
  else{
   marker_legend(12,228,"N:","NESTED",NESTED_MARK_COLOR,c.ink);
   marker_legend(84,228,"H:","HIDDEN",HIDDEN_MARK_COLOR,c.ink);
   if(m->row[u->cursor].mode!=STAY_STOCK)footer_badge(&c,204,228,(struct footer_action){"SAMP SEL:",u->hidden_visible[u->cursor]?"UNHIDE":"HIDE"});
  }
  softkeys(&c,u->shift,"B1 ABOUT",u->show_hidden?"B2 HIDDEN ON":"B2 HIDDEN OFF","B3 SETTINGS");
 }else if(u->screen==SETTINGS){
  const char*labels[]={"ORGANIZE","SKIN","TIMEOUT","MANUAL"};
  struct prefs p=u->draft;
  struct skin selected_theme=atb_theme((unsigned)(u->edit&&u->row==SET_SKIN?p.skin:u->skin));
  char timeout[16];if(p.timeout)snprintf(timeout,sizeof timeout,"%d SEC",p.timeout);else snprintf(timeout,sizeof timeout,"OFF");
  const char*values[]={p.fixed?"FIXED SIZE":"AUTO RESIZE",selected_theme.name,timeout,"OPEN"};
  text(12,50,1,u->edit?"EDIT PREFERENCE":"SELECT PREFERENCE",c.muted);
  for(int i=0;i<SET_COUNT;i++){
   bool sel=i==u->row;int y=64+30*i;
   box(12,y,296,27,sel?c.selected:c.normal);
   text(18,y+4,1,labels[i],sel?c.hit:c.muted);
   text(300-(int)strlen(values[i])*6,y+14,1,values[i],sel?c.hit:c.ink);
  }
  struct footer_action keys[]={{"DATA:",u->edit?"SAVE":"EDIT"},{"+/-:",u->edit?"CHANGE":"SELECT"},{"B3:",u->edit?"CANCEL":"BACK"}};
  footer_row(&c,215,keys,3);
  text(12,229,1,u->save_error?"SAVE FAILED / UNCERTAIN":u->edit?"EDITING - DATA TO CONFIRM":u->skin!=u->saved.skin?"SKIN PREVIEW - SAVE SKIN TO KEEP":"SAVED SETTINGS",u->save_error?0xff6868:c.muted);
  softkeys(&c,u->shift,"B1 ABOUT","",u->edit?"B3 CANCEL":"B3 BACK");
 }else if(u->screen==ABOUT){
  box(12,60,296,2,c.accent);
  text(18,75,2,"ANTONIO THE BOUNCER",c.ink);
  text(18,102,1,"BOOT SELECTOR FOR MPC",c.muted);
  text(18,124,2,"OSCILLUNE",c.accent);
  text(18,150,1,"INDEPENDENT HOMEBREW",c.ink);
  text(18,167,1,"GPLV3+  KEEP BACKUPS",c.ink);
  text(18,184,1,"SCAN TO VISIT WEBSITE",c.accent);
  enum{ QR_SCALE=3, QR_MARGIN=4 };
  const int qr_x=191,qr_y=94,qr_width=(ATB_QR_SIZE+2*QR_MARGIN)*QR_SCALE;
  box(qr_x,qr_y,qr_width,qr_width,0xffffff);
  for(int y=0;y<ATB_QR_SIZE;y++)for(int x=0;x<ATB_QR_SIZE;x++)if(atb_qr[y][x])
   box(qr_x+(x+QR_MARGIN)*QR_SCALE,qr_y+(y+QR_MARGIN)*QR_SCALE,QR_SCALE,QR_SCALE,0);
  splash_lettering(18,222,1,"oscillune.github.io",c.accent,0);
  footer_badge(&c,246,220,(struct footer_action){"B3:","BACK"});
  softkeys(&c,u->shift,"B1 ABOUT","","B3 BACK");
 }else if(u->screen==MANUAL){
  static const char*const lines[][8]={
   {"BOOT AND NAVIGATION","DATA TURN - MOVE SELECTION","DATA PRESS / PAD - BOOT","PADS 1 TO 5 OR 8 ON THIS PAGE","PAD BANK / - / + - SWITCH PAGE","PLAY - ANTONIO SONG LOOP","STOP - SONG STOP / RESET","SHIFT B3 TWICE - QUIT"},
   {"SETTINGS","B3 - SETTINGS / BACK","DATA - SELECT THEN EDIT","DATA / -/+ - CHANGE VALUE","DATA PRESS - SAVE VALUE","K3 - SKIN PREVIEW","STATIC PADS - SELECTABLE SLOTS","SAVE SKIN IN SETTINGS"},
   {"SAFE BOOT","STOCK TIMER 20 SEC DEFAULT","0 OFF - 5 TO 60 SEC IN 5S STEPS","ANY INTENT CANCELS TIMER","BACK UP BEFORE MOD TESTS","STOCK TILE - FAREWELL","NESTED PATH TEXT IS BLUE","GITHUB.COM/OSCILLUNE/ATB"},
   {"ENTRY MANAGEMENT","ERASE - REMOVE SELECTED MOD","REMOVE FROM LIST KEEPS FILES","ERASE FROM SD DELETES ALL MOD FILES","CHOOSE YES THEN DATA - DEFAULT NO","STOCK CANNOT BE REMOVED","NESTED / SHARED PATHS NOT ERASED","PREFER HIDE OR REMOVE FROM LIST"},
   {"HIDDEN ENTRIES","SAMPLE SELECT - HIDE / UNHIDE","B2 - SHOW HIDDEN ON / OFF","H MARKS A HIDDEN ENTRY","HIDE DOES NOT DELETE FILES","STOCK ALWAYS VISIBLE","HIDDEN STATUS SAVED SEPARATELY","FOR TEMPORARY REMOVAL, USE SAMPLE SELECT (HIDE)."},
   {"PLAYER - AUDIO AND VIDEO","SAMPLE - OPEN PLAYER","MEDIA FILES IN SD:/PLAYER/","DATA / PLAY - OPEN FILE","PLAY - PLAY OR PAUSE","STOP - REWIND","B2 - VISUALIZER OR VIDEO MODE","B3 - BACK THEN EXIT TO ANTONIO"}
  };
  snprintf(line,sizeof line,"PAGE %d/6",u->manual+1);text(12,50,1,line,c.muted);
  for(int i=0;i<8;i++)text(16,69+i*20,1,lines[u->manual][i],i?c.ink:c.accent);
  struct footer_action keys[]={{"DATA TURN:","PAGE"},{"+/-:","PAGE"},{"B3:","BACK"}};
  footer_row(&c,225,keys,3);
  softkeys(&c,u->shift,"B1 ABOUT","","B3 BACK");
 }else if(u->screen==POWER_CONFIRM){
  box(12,60,296,2,c.accent);
  text(18,90,2,"POWER OFF MPC?",c.ink);
  confirmation_tiles(&c,u->confirm_yes);
  softkeys(&c,false,"","","B3 CANCEL");
 }else{
  box(12,60,296,2,c.accent);
  text(18,75,1,"SELECTED BOOT ENTRY",c.muted);
  text(18,92,strlen(m->row[u->cursor].label)>22?1:2,m->row[u->cursor].label,c.accent);
  if(u->screen==ERASE_MENU){
   const char*choices[]={"REMOVE FROM LIST","ERASE FROM SD"};
   for(int i=0;i<2;i++){int y=123+i*36;bool sel=i==u->erase_choice;box(12,y,296,29,sel?c.selected:c.normal);text(20,y+8,2,choices[i],sel?c.hit:c.ink);}
   text(18,201,1,u->erase_choice?"PERMANENT - KEEP FILES: HIDE OR REMOVE FROM LIST":"FOR TEMPORARY REMOVAL, USE SAMPLE SELECT (HIDE).",c.accent);
   struct footer_action keys[]={{"DATA:","SELECT"},{"+/-:","CHOOSE"},{"B3:","CANCEL"}};
   footer_row(&c,220,keys,3);
  }else{
   text(18,120,2,u->erase_choice?"PERMANENT ERASE?":"REMOVE FROM LIST?",c.ink);
   text(18,145,1,u->erase_choice?"ALL DEDICATED MOD FILES WILL BE LOST":"KEEP MOD FILES - UPDATE MENU",u->erase_choice?c.accent:c.muted);
   text(18,155,1,u->erase_choice?"KEEP FILES: HIDE FIRST OR REMOVE FROM LIST.":"FOR TEMPORARY REMOVAL, USE SAMPLE SELECT (HIDE).",c.accent);
   confirmation_tiles(&c,u->confirm_yes);
  }
  softkeys(&c,u->shift,"","", "B3 CANCEL");
 }
 if(u->quit_until&&age<u->quit_until){
  box(0,216,320,24,c.accent);
  text(8,225,1,"HOLD SHIFT AND PRESS B3 AGAIN TO QUIT",c.bg);
 }
 hw_screen_flush(0,0,320,240);
}
/* Match Player's final confirmed rear-power notice: best-effort flush with
 * bounded retry before releasing the framebuffer. No button or timer path
 * can call this without the reserved, already-confirmed exit result. */
static void power_final_notice(int rc,int skin){
 if(rc!=ATB_POWER_EXIT||hw_screen_failed||!hw_fb)return;
 struct skin c=atb_theme((unsigned)skin);
 box(0,0,320,240,c.bg);
 text(12,29,2,"REAR POWER",c.ink);
 box(12,60,296,2,c.accent);
 const char*msg="POWERING OFF";
 text((320-(int)strlen(msg)*12)/2,113,2,msg,c.ink);
 for(unsigned tries=0;tries<9&&!hw_screen_failed;tries++){
  if(hw_screen_retry_pending){
   struct timespec delay={.tv_sec=0,.tv_nsec=64000000};
   (void)nanosleep(&delay,NULL);
  }
  hw_screen_flush(0,0,320,240);
  if(!hw_screen_retry_pending)break;
 }
}
/* A confirmed rear-power action remains authorized even if the LCD fails
 * while displaying its final notice, as in standalone Player. */
static int selector_exit_result(int rc,int stock){
 return rc==ATB_POWER_EXIT?rc:active&&!hw_screen_failed&&rc?rc:stock+1;
}
static void farewell(int index,int accepted,const char*name){
 struct skin c=atb_theme((unsigned)index);
 const char *line=accepted?"YOU'RE ON THE LIST.":"VIP NIGHT IS OVER.";
 box(0,0,320,240,c.bg);
 if(accepted&&name){
  int scale=strlen(name)>24?1:2;
  text((320-6*scale*(int)strlen(name))/2,82,scale,name,c.accent);
 }
 text((320-12*(int)strlen(line))/2,108,2,line,accepted&&c.ink==c.accent?c.muted:c.ink);
}
static void change_setting(struct ui*u,int dir){
 struct prefs*p=&u->draft;
 switch(u->row){
 case SET_LAYOUT:p->fixed=!p->fixed;break;
 case SET_SKIN:p->skin=(p->skin+ATB_THEME_TOTAL+dir)%ATB_THEME_TOTAL;u->skin=p->skin;break;
 case SET_TIMEOUT:p->timeout=((p->timeout/5+13+dir)%13)*5;break;
 default:break;
 }
}
static void cancel_edit(struct ui*u){
 if(u->edit&&u->row==SET_SKIN)u->skin=u->edit_skin_before;
 u->draft=u->saved;u->edit=0;u->save_error=false;
}
static void settings_open(struct ui*u){cancel_edit(u);u->screen=SETTINGS;u->row=0;}
static void begin_setting_edit(struct ui*u){
 u->edit=1;u->save_error=false;u->draft=u->saved;u->edit_skin_before=u->skin;
 if(u->row==SET_SKIN)u->draft.skin=u->skin;
}
static int save_setting_edit(struct ui*u,const char*path){
 if(!u->edit||prefs_save(path,&u->draft)<0){u->save_error=true;return -1;}
 u->saved=u->draft;if(u->row==SET_SKIN)u->skin=u->saved.skin;
 u->edit=0;u->save_error=false;return 0;
}
static int changed_abs(int*prev,int val){
 if(*prev<0){*prev=val;return 0;}
 if(abs(*prev-val)<2)return 0;
 *prev=val;return 1;
}
typedef struct {size_t sent,len;unsigned char buf[16*12+20*3+8*3+12];unsigned signature;bool initialized;} ATBLights;
static void atb_lights_send(int fd,ATBLights*l){
 if(l->sent==l->len)return;
 struct pollfd out={fd,POLLOUT,0};
 if(poll(&out,1,0)<=0||!(out.revents&POLLOUT))return;
 ssize_t n=write(fd,l->buf+l->sent,l->len-l->sent);
 if(n>0)l->sent+=(size_t)n;
}
/* Normalize the skin's actual RGB hue to readable MIDI RGB levels.
 * Available slots have a weak glow (max 10/127), selected matches tile hue
 * with a brighter maximum (48/127). Near-black monochrome remains dim neutral. */
enum { PAD_DIM_LEVEL=10,PAD_SELECTED_LEVEL=48 };
struct atb_pad_rgb {unsigned r,g,b;};
static struct atb_pad_rgb pad_skin_rgb(uint32_t color,unsigned level){
 unsigned r=(color>>16)&255,g=(color>>8)&255,b=color&255;
 unsigned max=r>g?r:g;if(b>max)max=b;
 if(!max)return (struct atb_pad_rgb){3,3,3};
 return (struct atb_pad_rgb){(r*level+max/2)/max,(g*level+max/2)/max,(b*level+max/2)/max};
}
static void lights_frame(ATBLights*l,unsigned slots,int selected,int bank,bool erase,bool nav,bool active,bool hide,bool show,unsigned skin){
 l->sent=0;l->len=16*12;
 struct skin theme=atb_theme(skin);
 struct atb_pad_rgb dim=pad_skin_rgb(theme.bg,PAD_DIM_LEVEL),bright=pad_skin_rgb(theme.selected,PAD_SELECTED_LEVEL);
 for(unsigned p=0;p<16;p++){
  struct atb_pad_rgb rgb={0,0,0};
  if(active&&p<slots)rgb=(int)p==selected?bright:dim;
  pad_color_msg(l->buf+12*p,(int)p,rgb.r,rgb.g,rgb.b);
 }
 for(unsigned i=0;i<sizeof atb_button_cc;i++){
  unsigned cc=atb_button_cc[i];deck_cc(l->buf+l->len,cc,atb_button_value(cc,erase,nav,bank>=0,active,hide,show));l->len+=3;
 }
 for(unsigned i=0;i<8;i++){deck_cc(l->buf+l->len,57+i,active&&(int)i==bank?8:0);l->len+=3;}
 /* Stock fader address 16; low static white instead of full level. */
 pad_color_msg(l->buf+l->len,ATB_FADER_INDEX,active?16:0,active?16:0,active?16:0);l->len+=12;
}
static void lights_tick(int fd,ATBLights*l,unsigned slots,int selected,int bank,bool erase,bool nav,bool active,bool hide,bool show,unsigned skin){
 atb_lights_send(fd,l);
 if(l->sent!=l->len)return;
 unsigned sig=slots|((unsigned)(selected+1)<<5)|((unsigned)(bank+1)<<10)|(erase?1u<<15:0)|(nav?1u<<16:0)|(active?1u<<17:0)|(hide?1u<<18:0)|(show?1u<<19:0)|((active&&slots?skin:0u)<<20);
 if(l->initialized&&sig==l->signature)return;
 lights_frame(l,slots,selected,bank,erase,nav,active,hide,show,skin);l->signature=sig;l->initialized=true;
 atb_lights_send(fd,l);
}
static void atb_lights_blank(int fd,ATBLights*l){
 const struct timespec delay={.tv_nsec=5000000L};
 for(unsigned i=0;l->sent<l->len&&i<12;i++){atb_lights_send(fd,l);if(l->sent<l->len)nanosleep(&delay,NULL);}
 if(l->sent<l->len)return;
 lights_frame(l,0,-1,-1,false,false,false,false,false,0);
 for(unsigned i=0;l->sent<l->len&&i<12;i++){atb_lights_send(fd,l);if(l->sent<l->len)nanosleep(&delay,NULL);}
}
#ifndef ATB_RENDER_TEST
#ifdef ATB_LOOP_TEST
extern int atb_test_midi(void);
#define midi atb_test_midi
#else
static int midi(void){
 FILE*f=fopen("/proc/asound/cards","r");if(!f)return -1;
 char line[256],p[48];int n,fd=-1;
 while(fgets(line,sizeof line,f))if(strstr(line,"Control Surface")&&sscanf(line,"%d",&n)==1){
  snprintf(p,sizeof p,"/dev/snd/midiC%dD0",n);
  fd=open(p,O_RDWR|O_NONBLOCK|O_CLOEXEC);break;
 }
 fclose(f);if(fd<0)return -1;
 for(int st=SNDRV_RAWMIDI_STREAM_OUTPUT;st<=SNDRV_RAWMIDI_STREAM_INPUT;st++){
  struct snd_rawmidi_params x={.stream=st,.buffer_size=4096,.avail_min=1,.mode=SNDRV_RAWMIDI_MODE_FRAMING_NONE};
  if(ioctl(fd,SNDRV_RAWMIDI_IOCTL_PARAMS,&x)<0){hw_midi_close(fd);return -1;}
 }
 return fd;
}
#endif
enum { ATB_PLAYER_EXIT=66 };
static int atb_resume_save(const char*path,int skin,bool show,int cursor){
 if(!path||!*path||skin<0||skin>=ATB_THEME_TOTAL||cursor<0||cursor>=MENU_MAX)return -1;
 char raw[64],tmp[PATH_MAX]={0};int n=snprintf(raw,sizeof raw,"%d %d %d\n",skin,show?1:0,cursor);
 if(n<0||n>=(int)sizeof raw||atb_file_temp(path,tmp,raw,(size_t)n))return -1;
 if(rename(tmp,path)){unlink(tmp);return -1;}return 0;
}
static bool atb_resume_load(const char*path,int*skin,bool*show,int*cursor,int count){
 if(!path||!*path)return false;
 char raw[ATB_CONFIG_LIMIT];size_t n=0;if(atb_read_config(path,raw,&n)||n>=64)return false;
 raw[n]=0;const int max[]={ATB_THEME_TOTAL-1,1,count-1};int values[3];
 if(atb_parse_int_fields(raw,values,max,3))return false;
 *skin=values[0];*show=values[1]!=0;*cursor=values[2];unlink(path);return true;
}
static int loop(struct menu*m,const char*runtime_cfg,const char*settings,const char*song){
 int fd=midi();if(fd<0){fprintf(stderr,"ATB MIDI open failed errno=%d\n",errno);return m->stock+1;}
 if(hw_screen_open()<0){fprintf(stderr,"ATB DRM open failed errno=%d\n",errno);hw_midi_close(fd);return m->stock+1;}
 hw_install_stop_signals(stop);int rc=0,splash=1;
 struct midi_parser parser={0};struct atb_redraw redraw={0};
 const char *reason="loop exit";unsigned long events=0, faders=0, paints=0;
 fprintf(stderr,"ATB %s selector entered\n",ATB_BUILD_VERSION);
 struct ui u={0};prefs_load(settings,&u.saved);u.draft=u.saved;u.skin=u.saved.skin;
 char hidden_path[PATH_MAX]={0};struct atb_hidden hidden={0};struct menu view;int visible_map[MENU_MAX];
 (void)atb_hidden_path(getenv("ATB_SD_ROOT"),hidden_path);
 bool hidden_ok=hidden_path[0]&&atb_hidden_load(hidden_path,m,&hidden)==0;
 if(hidden_path[0]&&!hidden_ok){fprintf(stderr,"ATB hidden config invalid; showing all entries\n");u.notice="HIDDEN STATE INVALID";}
 const char*player_env=getenv("ATB_PLAYER_AVAILABLE");u.player_available=player_env&&!strcmp(player_env,"1");
 const char*resume_path=getenv("ATB_RESUME_PATH");int previous_cursor=0;
 bool resumed=atb_resume_load(resume_path,&u.skin,&u.show_hidden,&previous_cursor,m->count);
 atb_visibility_view(m,&hidden,u.show_hidden,&view,visible_map,u.hidden_visible);
 if(resumed){u.cursor=atb_view_cursor(&view,visible_map,previous_cursor,0);u.cancelled=true;splash=0;if(getenv("ATB_PLAYER_FAILED"))u.notice="PLAYER COULD NOT START";}
 int volume=emu_main_volume_snapshot(fd);
 if(volume>=0)atb_music_volume((unsigned)volume);
 int last_volume=volume,last_k3=-1,last_fader=-1;
 struct timespec begin,at;
 if(clock_gettime(CLOCK_MONOTONIC,&begin)<0){hw_screen_close();hw_midi_close(fd);return m->stock+1;}
 int power_fd=-1;
#if !defined(ATB_LOOP_TEST)
 int grabbed=0;power_fd=atb_power_open(&grabbed);
 struct atb_power_press power_press={0};
#endif
 struct transition pending={0};ATBLights lights={0};int previous_music=-1,previous_rem=-2;
 if(splash)splash_paint();else paint(&view,&u,0);
 while(active&&!hw_screen_failed&&!rc){
  if(clock_gettime(CLOCK_MONOTONIC,&at)<0){reason="clock failed";break;}
  long age=elapsed_ms(begin,at);
  if(u.quit_until&&age>=u.quit_until){u.quit_until=0;if(!splash&&!pending.row)atb_redraw_request(&redraw);}
  if(splash&&age>=1250){splash=0;atb_redraw_request(&redraw);}
  int rem=atb_timeout_remaining(u.saved.timeout,u.cancelled,age),mus=atb_music_state();
  if(!splash&&!pending.row&&(rem!=previous_rem||mus!=previous_music))atb_redraw_request(&redraw);
  previous_rem=rem;previous_music=mus;
  bool home=!splash&&!pending.row&&u.screen==HOME;
  int page=atb_page_for_cursor(&view,u.saved.fixed,u.cursor),first=atb_page_start(&view,u.saved.fixed,page),shown=atb_page_size(&view,u.saved.fixed,page);
  bool confirming=!splash&&!pending.row&&(u.screen==POWER_CONFIRM||u.screen==ERASE_CONFIRM);
  bool nav=!splash&&!pending.row&&(home||u.screen==SETTINGS||u.screen==MANUAL||u.screen==ERASE_MENU||confirming);
  lights_tick(fd,&lights,home?(unsigned)shown:confirming?2u:0u,home?u.cursor-first:confirming?(u.confirm_yes?1:0):-1,home?page:-1,home&&view.row[u.cursor].mode!=STAY_STOCK,nav,!pending.row,home&&hidden_ok&&view.row[u.cursor].mode!=STAY_STOCK,home&&u.player_available,(unsigned)u.skin);
  struct pollfd polls[2]={{fd,POLLIN,0},{power_fd,POLLIN,0}};
  int wait=pending.row?atb_transition_wait(&pending,age):25;if(wait>25)wait=25;
  int ready=poll(polls,2,wait);
  struct pollfd p=polls[0];
  if(!active||hw_screen_failed)break;
  if(ready<0&&errno==EINTR)continue;
  if(ready<0||(p.revents&(POLLERR|POLLHUP|POLLNVAL))){reason="MIDI poll failed";fprintf(stderr,"ATB MIDI poll revents=%x errno=%d\n",p.revents,errno);break;}
#if !defined(ATB_LOOP_TEST)
  if(power_fd>=0&&(polls[1].revents&POLLIN)){
   struct input_event ev[16];ssize_t n=read(power_fd,ev,sizeof ev);
   for(size_t i=0;n>0&&i<(size_t)n/sizeof *ev;i++){
    if(ev[i].type==EV_SYN&&ev[i].code==SYN_DROPPED){atb_power_dropped(&power_press);continue;}
    if(ev[i].type==EV_KEY&&ev[i].code==KEY_POWER&&atb_power_event(&power_press,ev[i].value,age)&&!pending.row&&u.screen!=POWER_CONFIRM){
      u.cancelled=true;u.power_return=u.screen;u.screen=POWER_CONFIRM;u.confirm_yes=false;splash=0;u.quit_until=0;atb_redraw_request(&redraw);
    }
   }
  }
  if(power_fd>=0&&(polls[1].revents&(POLLERR|POLLNVAL|POLLHUP))){close(power_fd);power_fd=-1;atb_power_dropped(&power_press);}
#endif
  if(p.revents&POLLIN){
   unsigned char b[64];ssize_t n=read(fd,b,sizeof b);
   if(n<0&&(errno==EAGAIN||errno==EINTR))continue;
   if(n<=0){reason="MIDI read failed";fprintf(stderr,"ATB MIDI read result=%ld errno=%d\n",(long)n,errno);break;}
   int splash_batch=splash;
   for(ssize_t i=0;i<n&&!rc&&active&&!hw_screen_failed;i++){
    int status,a,x;if(!atb_midi_byte(&parser,b[i],&status,&a,&x))continue;
    events++;
    bool down=status==ATB_BUTTON_ON&&x;
    if(status==ATB_BUTTON_OFF||(status==ATB_BUTTON_ON&&!x)){
      if(a==ATB_SHIFT&&u.shift){u.shift=false;atb_redraw_request(&redraw);}
      if(a==ATB_B3)u.b3_down=false;
      if(a==ATB_DATA_PRESS)u.data_down=false;
      continue;
    }
    if(down&&a==ATB_STOP){u.cancelled=true;atb_music_stop();atb_redraw_request(&redraw);continue;}
    if(down&&a==ATB_DATA_PRESS){if(u.data_down)continue;u.data_down=true;}
    if(pending.row)continue;
    int vol=status==ATB_CONTROL_CHANGE&&a==ATB_VOLUME_CC&&(last_volume<0?(last_volume=x,1):changed_abs(&last_volume,x));
    if(vol)atb_music_volume(x);
    if(u.screen==POWER_CONFIRM||u.screen==ERASE_CONFIRM){
      bool power=u.screen==POWER_CONFIRM;
      enum atb_confirm_action choice=atb_confirm_event(&u.confirm_yes,status,a,x);
      if(choice==CONFIRM_CANCEL){
       u.screen=power?u.power_return:ERASE_MENU;u.confirm_yes=false;
      }else if(choice==CONFIRM_ACCEPT){
       u.confirm_yes=false;
       if(power){reason="rear power confirmed";rc=ATB_POWER_EXIT;break;}
       int result=atb_remove_entry(m,visible_map[u.cursor],u.erase_choice,getenv("ATB_SD_ROOT"),getenv("ATB_CONFIG_PATH"),runtime_cfg);
       if(result==-2){reason="config rollback failed";rc=m->stock+1;break;}
       if(result>=0){
        hidden_ok=hidden_path[0]&&atb_hidden_load(hidden_path,m,&hidden)==0;
        atb_visibility_view(m,&hidden,u.show_hidden,&view,visible_map,u.hidden_visible);
        if(u.cursor>=view.count)u.cursor=view.count-1;u.notice=result==1?"ERASE INCOMPLETE - ENTRY REMOVED":u.erase_choice?"ERASED FROM SD":"REMOVED FROM LIST";
       }else u.notice="REMOVAL REFUSED";
       u.screen=HOME;
      }
      if(choice!=CONFIRM_IGNORE)atb_redraw_request(&redraw);
      continue;
    }
    int k3=status==ATB_CONTROL_CHANGE&&a==ATB_K3_CC&&changed_abs(&last_k3,x);
    int fader=status==ATB_CONTROL_CHANGE&&a==ATB_FADER_CC&&changed_abs(&last_fader,x);
    if(fader)faders++;
    int turn=status==ATB_CONTROL_CHANGE&&a==ATB_DATA_CC&&x;
    int pad=status==ATB_PAD_ON&&x;
    bool intended=down||pad||turn||k3||fader||vol;
    if(!intended)continue;
    if(!u.cancelled){u.cancelled=true;atb_redraw_request(&redraw);}
    if(down&&a==ATB_SHIFT){u.shift=true;atb_redraw_request(&redraw);}
    if(down&&a==ATB_PLAY){atb_music_start(song);atb_redraw_request(&redraw);continue;}
    if(splash_batch){if(splash){splash=0;atb_redraw_request(&redraw);}continue;}
    if(down&&a==ATB_B3){
     if(u.b3_down)continue;
     u.b3_down=true;
     if(u.shift){
      if(u.quit_until&&age<u.quit_until){reason="explicit quit";rc=m->stock+1;break;}
      u.quit_until=age+3000;
     }else{
      u.quit_until=0;
      if(u.screen==HOME)settings_open(&u);
      else if(u.screen==SETTINGS&&u.edit)cancel_edit(&u);
      else if(u.screen==MANUAL)u.screen=SETTINGS;
      else if(u.screen==ERASE_CONFIRM)u.screen=ERASE_MENU;
      else if(u.screen==ERASE_MENU)u.screen=HOME;
      else {if(u.screen==SETTINGS)cancel_edit(&u);u.screen=HOME;}
     }
     atb_redraw_request(&redraw);continue;
    }
    if(down&&a==ATB_B1&&u.screen!=ERASE_MENU){
     if(u.screen==SETTINGS)cancel_edit(&u);
     u.screen=ABOUT;atb_redraw_request(&redraw);continue;
    }
    if(k3){
      unsigned next=atb_knob((unsigned)u.skin,x,ATB_THEME_TOTAL);
      if((u.screen!=SETTINGS||(u.edit&&u.row==SET_SKIN))&&u.skin!=(int)next){
       u.skin=(int)next;if(u.screen==SETTINGS)u.draft.skin=u.skin;
       atb_redraw_request(&redraw);
      }
      continue;
    }
    if(fader)continue; /* static functional lights: slider is not a setting */
    int dir=turn?(x<=64?1:-1):down&&a==ATB_PLUS?1:down&&a==ATB_MINUS?-1:0;
    if(u.screen==HOME&&down&&a==ATB_SAMPLE){
     if(!u.player_available||atb_resume_save(resume_path,u.skin,u.show_hidden,visible_map[u.cursor])){
      u.notice="PLAYER UNAVAILABLE";atb_redraw_request(&redraw);continue;
     }
     reason="player selected";rc=ATB_PLAYER_EXIT;break;
    }
    if(u.screen==HOME&&down&&(a==ATB_SAMPLE_SELECT||a==ATB_B2)){
     if(!hidden_ok){u.notice="HIDDEN STATE UNAVAILABLE";atb_redraw_request(&redraw);continue;}
     int old=visible_map[u.cursor],fallback=u.cursor;u.notice=NULL;
     if(a==ATB_B2){u.show_hidden=!u.show_hidden;}
     else if(old==m->stock){u.notice="STOCK IS PROTECTED";atb_redraw_request(&redraw);continue;}
     else{
      struct atb_hidden next=hidden;next.rows[old]=!next.rows[old];
      if(atb_hidden_save(hidden_path,m,&next)<0){u.notice="HIDE SAVE FAILED / UNCERTAIN";atb_redraw_request(&redraw);continue;}
      hidden=next;u.notice=hidden.rows[old]?"ENTRY HIDDEN":"ENTRY UNHIDDEN";
     }
     atb_visibility_view(m,&hidden,u.show_hidden,&view,visible_map,u.hidden_visible);
     u.cursor=atb_view_cursor(&view,visible_map,old,fallback);
     atb_redraw_request(&redraw);continue;
    }
    if(u.screen==HOME&&down&&a==9){
     if(view.row[u.cursor].mode==STAY_STOCK){u.notice="STOCK IS PROTECTED";atb_redraw_request(&redraw);continue;}
     u.erase_choice=0;u.notice=NULL;u.screen=ERASE_MENU;atb_redraw_request(&redraw);continue;
    }
    if(u.screen==ERASE_MENU){
     if(dir)u.erase_choice=!u.erase_choice;
     else if(down&&a==ATB_DATA_PRESS){
      if(u.erase_choice&&atb_nested(&view.row[u.cursor])){u.notice="NESTED - REMOVE FROM LIST";u.screen=HOME;}
      else{u.screen=ERASE_CONFIRM;u.confirm_yes=false;}
     }
     atb_redraw_request(&redraw);continue;
    }
    if(u.screen==SETTINGS){
     if(!dir&&!(down&&a==ATB_DATA_PRESS))continue;
     if(dir){if(u.edit)change_setting(&u,dir);else u.row=(u.row+SET_COUNT+dir)%SET_COUNT;}
     else if(down&&a==ATB_DATA_PRESS){
      if(u.row==SET_MANUAL&&!u.edit){u.screen=MANUAL;u.manual=0;}
      else if(!u.edit)begin_setting_edit(&u);
      else (void)save_setting_edit(&u,settings);
     }
     atb_redraw_request(&redraw);continue;
    }
    if(u.screen==MANUAL){if(dir){u.manual=(u.manual+6+dir)%6;atb_redraw_request(&redraw);}continue;}
    if(u.screen!=HOME)continue;
    int old_cursor=u.cursor;
    int selected=atb_page_event(status,a,x,&view,&u.cursor,u.saved.fixed);
    if(selected)selected=visible_map[selected-1]+1;
    if(selected){
      reason=selected==m->stock+1?"explicit stock":"explicit mod";
      atb_music_stop();farewell(u.skin,selected!=m->stock+1,m->row[selected-1].label);hw_screen_flush(0,0,320,240);
      if(clock_gettime(CLOCK_MONOTONIC,&at)<0){rc=m->stock+1;continue;}
      atb_transition_arm(&pending,selected,elapsed_ms(begin,at));
    }else if(old_cursor!=u.cursor){u.notice=NULL;atb_redraw_request(&redraw);}
   }
  }
  /* Process input before timeout or deliberate transition, including song controls. */
  if(!rc&&active&&!hw_screen_failed){
   if(clock_gettime(CLOCK_MONOTONIC,&at)<0){reason="clock failed";break;}
   age=elapsed_ms(begin,at);
   if(pending.row&&!hw_screen_retry_pending)rc=atb_transition_ready(&pending,age);
   else if(atb_timeout_remaining(u.saved.timeout,u.cancelled,age)==0){reason="timeout";rc=m->stock+1;}
   if(hw_screen_retry_pending){
    if(age>=redraw.next){redraw.next=age+64;hw_screen_flush(0,0,320,240);}
   }else if(!splash&&!pending.row&&!rc&&atb_redraw_due(&redraw,age)){paint(&view,&u,age);paints++;}
  }
 }
 power_final_notice(rc,u.skin);
 if(rc!=ATB_POWER_EXIT){if(hw_screen_failed)reason="DRM fatal";else if(!active)reason="signal";}
 fprintf(stderr,"ATB exit reason=%s rc=%d events=%lu slider=%lu paints=%lu screen=%d cursor=%d\n",reason,rc,events,faders,paints,(int)u.screen,u.cursor+1);
 atb_music_stop();
 atb_lights_blank(fd,&lights);
 if(power_fd>=0)close(power_fd);
 hw_screen_close();hw_midi_close(fd);
 return selector_exit_result(rc,m->stock);
}

#ifndef ATB_LOOP_TEST
int main(int argc,char**argv){
 struct menu m;if(argc==3&&!strcmp(argv[1],"--validate"))return load_menu(argv[2],&m)==0?0:64;
 if(argc==2&&!strcmp(argv[1],"--restore-audio"))return emu_audio_restore_route();
 if(argc==5&&!strcmp(argv[1],"--resolve")){
  char*end;long i=strtol(argv[3],&end,10);
  if(*end||i<1||i>MENU_MAX||load_menu(argv[2],&m)<0)return 64;
  return resolve_row(&m,(int)i-1,argv[4])==0?0:64;
 }
 if((argc!=2&&argc!=4)||load_menu(argv[1],&m)<0)return 64;
 return loop(&m,argv[1],argc==4?argv[2]:NULL,argc==4?argv[3]:NULL);
}
#endif

#endif
