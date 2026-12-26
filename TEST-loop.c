/* Native real event-loop stress; fake display, blocked MIDI TX, no physical device/audio. */
#define ATB_LOOP_TEST 1
#include "selector.c"
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sys/socket.h>
static uint32_t pixels[320*240];uint32_t*hw_fb=pixels;int hw_stride=320;
int hw_screen_failed=0,hw_screen_retry_pending=0;
static int pair[2];static atomic_int flushes,starts,stops,volume_updates,last_volume_observed;
static long begin;
int atb_test_midi(void){return pair[0];}
int hw_screen_open(void){return 0;}
void hw_screen_close(void){}
void hw_midi_close(int fd){close(fd);}
void hw_install_stop_signals(void (*h)(int)){(void)h;}
void hw_screen_flush(int x,int y,int x1,int y1){(void)x;(void)y;(void)x1;(void)y1;atomic_fetch_add(&flushes,1);}
int atb_music_state(void){return MUSIC_OFF;}
void atb_music_volume(unsigned v){atomic_fetch_add(&volume_updates,1);atomic_store(&last_volume_observed,(int)v);}
void atb_music_stop(void){atomic_fetch_add(&stops,1);}
void atb_music_start(const char*s){(void)s;atomic_fetch_add(&starts,1);}
static void msg(unsigned char st,unsigned char a,unsigned char b){unsigned char m[]={st,a,b};assert(write(pair[1],m,3)==3);}
static void press(int n){msg(0x90,n,127);msg(0x80,n,0);}
static void*input(void*x){
 (void)x;usleep(1500000);
 press(ATB_SAMPLE_SELECT);press(ATB_B2);msg(0xb0,100,127);press(ATB_SAMPLE_SELECT);press(ATB_B2);
 press(9);press(ATB_B1);press(ATB_DATA_PRESS);msg(0xb0,ATB_VOLUME_CC,73);press(ATB_DATA_PRESS);press(ATB_B3);
 press(ATB_B3);
 unsigned char burst[3000];
 for(int i=0;i<1000;i++){burst[3*i]=0xb0;burst[3*i+1]=20;burst[3*i+2]=i%128;}
 for(int j=0;j<20;j++){assert(write(pair[1],burst,sizeof burst)==sizeof burst);usleep(1000);}
 msg(0xb0,100,1);msg(0xb0,100,1);press(ATB_DATA_PRESS);
 press(ATB_PLAY);press(ATB_STOP);press(ATB_PLAY);
 for(int j=0;j<20;j++){assert(write(pair[1],burst,sizeof burst)==sizeof burst);usleep(1000);}
 press(ATB_B3);press(ATB_B3);press(ATB_B1);
 usleep(100000);
 msg(0x90,ATB_SHIFT,127);press(ATB_B3);usleep(100000);press(ATB_B3);
 return NULL;
}
int main(void){
 struct atb_power_press power={0};assert(!atb_power_event(&power,1,10));assert(!atb_power_event(&power,2,20));assert(atb_power_event(&power,0,500));assert(!atb_power_event(&power,0,510));assert(!atb_power_event(&power,1,600));assert(!atb_power_event(&power,0,1700));assert(!atb_power_event(&power,1,1800));atb_power_dropped(&power);assert(!atb_power_event(&power,0,1900));
 bool yes=false;
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_DATA_PRESS,127)==CONFIRM_CANCEL);
 assert(!yes&&atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_PLUS,127)==CONFIRM_REDRAW&&yes);
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_DATA_PRESS,127)==CONFIRM_ACCEPT);
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_B3,127)==CONFIRM_CANCEL);
 assert(atb_confirm_event(&yes,ATB_CONTROL_CHANGE,ATB_DATA_CC,127)==CONFIRM_REDRAW&&!yes);
 assert(atb_confirm_event(&yes,ATB_PAD_ON,36,127)==CONFIRM_REDRAW&&yes);
 assert(atb_confirm_event(&yes,ATB_PAD_ON,37,127)==CONFIRM_REDRAW&&!yes);
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_PLAY,127)==CONFIRM_IGNORE);
 /* Parser handles interleaved clock and SysEx without fake button. */
 struct midi_parser p={0};int st,a,b;unsigned char fake[]={0xf0,0x47,0x7f,0x5c,0x42,0x00,0x00,0xf7,0xb0,20,0xf8,64,20,127};
 int count=0;for(size_t i=0;i<sizeof fake;i++)if(atb_midi_byte(&p,fake[i],&st,&a,&b)){assert(st==0xb0&&a==20);count++;}
 assert(count==2);
 assert(socketpair(AF_UNIX,SOCK_STREAM,0,pair)==0);
 int sz=1024;setsockopt(pair[0],SOL_SOCKET,SO_SNDBUF,&sz,sizeof sz);
 assert(fcntl(pair[0],F_SETFL,O_NONBLOCK)==0);
 struct menu m;assert(load_menu("selector-14-qa.cfg",&m)==0);
 char temp[]="/tmp/atb013-loop-hide.XXXXXX",root[PATH_MAX],boot[PATH_MAX],hidden_path[PATH_MAX];assert(mkdtemp(temp));assert(realpath(temp,root));snprintf(boot,sizeof boot,"%s/sampleboot",root);assert(!mkdir(boot,0700));assert(!setenv("ATB_SD_ROOT",root,1));assert(atb_hidden_path(root,hidden_path));
 pthread_t t;assert(pthread_create(&t,NULL,input,NULL)==0);
 begin=emu_volume_millis();int rc=loop(&m,"selector-14-qa.cfg",NULL,NULL);
 long elapsed=emu_volume_millis()-begin;assert(pthread_join(t,NULL)==0);close(pair[1]);
 assert(rc==m.stock+1&&elapsed<4000);
 assert(atomic_load(&flushes)<60);
 struct atb_hidden hidden;assert(atb_regular(hidden_path));assert(!atb_hidden_load(hidden_path,&m,&hidden)&&!hidden.rows[0]);assert(atomic_load(&starts)==2&&atomic_load(&stops)==2);
 assert(atomic_load(&volume_updates)==1&&atomic_load(&last_volume_observed)==73);
 ATBLights lights={0};lights_frame(&lights,5,0,1,true,true,true,true,true,0);assert(lights.len==288);
 for(unsigned i=0;i<sizeof atb_button_cc;i++){unsigned cc=atb_button_cc[i],v=lights.buf[192+3*i+2];assert(v==atb_button_value(cc,true,true,true,true,true,true));if(cc==53)assert(v==0);if(cc==6)assert(v==4);if(cc==36)assert(v==1);if(cc==9)assert(v==3);if(cc==35)assert(v==1);}
 for(int i=0;i<16;i++){const unsigned char*q=lights.buf+12*i;assert((q[8]!=0)==(i<5));}
 assert(lights.buf[lights.len-4]==16&&lights.buf[lights.len-3]==16&&lights.buf[lights.len-2]==16);
 /* All 18 palettes: actual color hue, constrained brightness, only available
    pads, moved selection and unchanged non-pad LED bytes. */
 unsigned char baseline[96];memcpy(baseline,lights.buf+192,96);
 for(unsigned skin=0;skin<ATB_THEME_TOTAL;skin++){
  struct skin theme=atb_theme(skin);struct atb_pad_rgb dim=pad_skin_rgb(theme.bg,10),bright=pad_skin_rgb(theme.selected,48);
  lights_frame(&lights,5,0,1,true,true,true,true,true,skin);
  for(unsigned p=0;p<16;p++){
   unsigned char*q=lights.buf+12*p;struct atb_pad_rgb want=p==0?bright:p<5?dim:(struct atb_pad_rgb){0,0,0};
   assert(q[7]==p&&q[8]==want.r&&q[9]==want.g&&q[10]==want.b);
   unsigned max=q[8]>q[9]?q[8]:q[9];if(q[10]>max)max=q[10];
   assert(max==(p==0?48:p<5?10:0));
  }
  assert(!memcmp(baseline,lights.buf+192,96));
  lights_frame(&lights,5,2,1,true,true,true,true,true,skin);
  assert(lights.buf[8]==dim.r&&lights.buf[9]==dim.g&&lights.buf[10]==dim.b);
  assert(lights.buf[32]==bright.r&&lights.buf[33]==bright.g&&lights.buf[34]==bright.b);
 }
 assert(socketpair(AF_UNIX,SOCK_STREAM,0,pair)==0);
 assert(fcntl(pair[0],F_SETFL,O_NONBLOCK)==0);assert(fcntl(pair[1],F_SETFL,O_NONBLOCK)==0);
 ATBLights wire={0};unsigned char packet[288];
 lights_tick(pair[0],&wire,5,0,1,true,true,true,true,true,0);
 assert(read(pair[1],packet,sizeof packet)==sizeof packet);
 for(int i=0;i<1000;i++)lights_tick(pair[0],&wire,5,0,1,true,true,true,true,true,0);
 assert(read(pair[1],packet,sizeof packet)<0&&errno==EAGAIN);
 lights_tick(pair[0],&wire,5,0,1,true,true,true,true,true,1);
 assert(read(pair[1],packet,sizeof packet)==sizeof packet);
 lights_tick(pair[0],&wire,5,2,1,true,true,true,true,true,1);
 assert(read(pair[1],packet,sizeof packet)==sizeof packet);
 close(pair[0]);close(pair[1]);
 puts("18 skin pad palettes: hue, dim/selected level, inactive off, movement, immutable non-pad LEDs; unchanged state sends no packets PASS");
 char resume[PATH_MAX];snprintf(resume,sizeof resume,"%s/resume",root);
 assert(!atb_resume_save(resume,17,true,7));int skin=0,cursor=0;bool show=false;
 assert(atb_resume_load(resume,&skin,&show,&cursor,m.count)&&skin==17&&show&&cursor==7&&access(resume,F_OK)<0);
 assert(!atb_resume_load(resume,&skin,&show,&cursor,m.count));
 assert(atb_resume_save(resume,19,true,7)<0);
 puts("Player resume private state round trip, bounds, cleanup PASS");
 printf("Real loop 40000 CC events, blocked TX, settings changes and double SHIFT+B3: rc=%d elapsed=%ldms paints=%d PASS\n",rc,elapsed,atomic_load(&flushes));
}
