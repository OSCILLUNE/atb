/* Exact selector glyph and final screen tested with a fake framebuffer. */
#define ATB_RENDER_TEST 1
#include "selector.c"
#include <assert.h>
static uint32_t pixels[320*240];uint32_t*hw_fb=pixels;int hw_stride=320;
int hw_screen_failed=0,hw_screen_retry_pending=0;
static unsigned flushes,busy,fail_on;
void hw_screen_flush(int a,int b,int c,int d){
 assert(a==0&&b==0&&c==320&&d==240);flushes++;
 if(fail_on&&flushes>=fail_on){hw_screen_failed=1;hw_screen_retry_pending=0;return;}
 if(busy){busy--;hw_screen_retry_pending=1;}else hw_screen_retry_pending=0;
}
int atb_music_state(void){return MUSIC_OFF;}
static void snap(const char*path){
 FILE*f=fopen(path,"wb");assert(f);fprintf(f,"P6\n320 240\n255\n");
 for(unsigned i=0;i<320*240;i++){unsigned p=pixels[i];unsigned char rgb[]={p>>16,p>>8,p};assert(fwrite(rgb,1,3,f)==3);}assert(!fclose(f));
}
int main(void){
 static const uint8_t q[]={14,17,1,2,4,0,4};struct skin c=atb_theme(0);
 for(int scale=1;scale<=3;scale++){
  box(0,0,320,240,c.bg);text(10,12,scale,"?",c.ink);
  for(int r=0;r<7;r++)for(int x=0;x<5;x++)for(int dy=0;dy<scale;dy++)for(int dx=0;dx<scale;dx++)
   assert(pixels[(12+r*scale+dy)*320+10+x*scale+dx]==((q[r]&(16>>x))?c.ink:c.bg));
 }
 struct menu m={.count=1,.stock=0};strcpy(m.row[0].label,"STOCK");strcpy(m.row[0].path,"-");m.row[0].mode=STAY_STOCK;
 struct ui u={0};u.saved=atb_defaults();u.screen=POWER_CONFIRM;paint(&m,&u,0);snap("qa/rear-power-question.ppm");
 for(int y=135;y<143;y++)for(int x=18;x<180;x++)assert(pixels[y*320+x]==c.bg);
 /* NO is the default, cancellation must not paint or return power code. */
 bool yes=false;
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_DATA_PRESS,127)==CONFIRM_CANCEL);
 flushes=0;power_final_notice(0,0);assert(flushes==0);
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_PLUS,127)==CONFIRM_REDRAW&&yes);
 assert(atb_confirm_event(&yes,ATB_BUTTON_ON,ATB_DATA_PRESS,127)==CONFIRM_ACCEPT);
 /* Best-effort retries; no actual poweroff. */
 busy=2;power_final_notice(ATB_POWER_EXIT,0);assert(flushes==3&&!hw_screen_failed&&!hw_screen_retry_pending);
 assert(selector_exit_result(ATB_POWER_EXIT,m.stock)==65);
 for(int y=164;y<202;y++)for(int x=22;x<298;x++)assert(pixels[y*320+x]==c.bg);
 unsigned ink=0;for(int y=113;y<127;y++)for(int x=88;x<232;x++)if(pixels[y*320+x]==c.ink)ink++;assert(ink>0);
 snap("qa/rear-power-final.ppm");
 flushes=0;fail_on=1;power_final_notice(ATB_POWER_EXIT,0);assert(flushes==1&&hw_screen_failed);
 assert(selector_exit_result(ATB_POWER_EXIT,m.stock)==65);
 assert(selector_exit_result(1,m.stock)==1);
 hw_screen_failed=0;fail_on=0;flushes=0;busy=99;power_final_notice(ATB_POWER_EXIT,0);assert(flushes==9&&hw_screen_retry_pending);
 assert(selector_exit_result(ATB_POWER_EXIT,m.stock)==65);
 puts("Selector ?: exact 5x7 glyph at 1x/2x/3x; explicit YES/DATA only; final POWERING OFF frame; retry cap and confirmed 65 preserved on mocked LCD failure PASS");
}
