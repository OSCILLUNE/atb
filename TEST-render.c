/* Native test of the exact on-device C renderer, no hardware or audio. */
#define ATB_RENDER_TEST 1
#include "selector.c"
#include <assert.h>
static uint32_t pixels[320*240];
uint32_t*hw_fb=pixels;int hw_stride=320;int hw_screen_failed=0;int hw_screen_retry_pending=0;
void hw_screen_flush(int x,int y,int x1,int y1){(void)x;(void)y;(void)x1;(void)y1;}
int atb_music_state(void){return MUSIC_OFF;}
static void capture(const char*name){
 char path[128];snprintf(path,sizeof path,"qa/%s.ppm",name);
 FILE*f=fopen(path,"wb");assert(f);fprintf(f,"P6\n320 240\n255\n");
 for(int i=0;i<320*240;i++){unsigned p=pixels[i];unsigned char rgb[]={p>>16,p>>8,p};assert(fwrite(rgb,1,3,f)==3);}
 fclose(f);
}
static void render(const char*name,struct menu*m,struct ui*u){paint(m,u,3000);capture(name);}
int main(void){
 assert(!strcmp(ATB_VERSION_BASE,"0.1.1")&&!strcmp(ATB_BUILD_VERSION,ATB_VERSION_BASE "." ATB_BUILD_REVISION));
 struct menu m;assert(load_menu("selector-14-qa.cfg",&m)==0&&m.count==14);
 struct ui u={0};u.player_available=true;u.saved=atb_defaults();u.draft=u.saved;
 render("home-fixed-page1",&m,&u);u.cursor=10;render("home-fixed-page3-four",&m,&u);
 struct menu two=m;two.count=12;two.stock=11;two.row[11]=m.row[13];u.cursor=10;
 render("home-fixed-balanced-four",&two,&u);
 /* Assert the third empty row remains background, and both rows use step 30. */
 struct skin c=atb_theme(0);assert(pixels[184*320+13]==c.bg);
 assert(pixels[64*320+13]==c.normal&&pixels[94*320+13]==c.normal&&pixels[124*320+13]==c.selected);
 struct menu only2=m;only2.count=2;only2.stock=1;only2.row[1]=m.row[13];u.cursor=0;
 render("home-fixed-only-two",&only2,&u);
 assert(pixels[128*320+13]==c.bg&&pixels[94*320+13]==c.normal);
 u.saved.fixed=0;u.cursor=8;render("home-auto-final-seven",&m,&u);
 u.cursor=0;render("home-auto-first-seven",&m,&u);
 struct menu thirteen=m;thirteen.count=13;thirteen.stock=12;thirteen.row[12]=m.row[13];u.cursor=7;render("home-auto-thirteen-final-six",&thirteen,&u);u.cursor=0;render("home-auto-thirteen-first-seven",&thirteen,&u);
 u.cursor=10;u.saved.fixed=1;settings_open(&u);render("settings",&m,&u);
 u.shift=true;render("settings-shift-quit",&m,&u);u.shift=false;
 u.edit=1;u.row=SET_TIMEOUT;render("settings-timeout-edit",&m,&u);
 u.draft.timeout=60;change_setting(&u,1);assert(u.draft.timeout==0);change_setting(&u,1);assert(u.draft.timeout==5);change_setting(&u,-1);assert(u.draft.timeout==0);change_setting(&u,-1);assert(u.draft.timeout==60);
 u.screen=ABOUT;render("about",&m,&u);
 
 u.screen=MANUAL;u.manual=0;render("manual",&m,&u);
 u.manual=4;render("manual-hide",&m,&u);
 u.manual=3;render("manual-erase",&m,&u);
 u.screen=ERASE_MENU;u.erase_choice=0;u.cursor=11;render("list-option",&m,&u);
 u.erase_choice=1;render("erase-options",&m,&u);
 u.screen=ERASE_CONFIRM;u.confirm_yes=false;render("erase-confirm",&m,&u);
 assert(pixels[169*320+23]==atb_theme((unsigned)u.skin).selected);u.confirm_yes=true;render("erase-confirm-yes",&m,&u);
 assert(pixels[169*320+173]==atb_theme((unsigned)u.skin).selected);u.erase_choice=0;u.confirm_yes=false;render("list-confirm-no",&m,&u);
 u.screen=POWER_CONFIRM;u.confirm_yes=false;render("rear-power-confirm",&m,&u);u.confirm_yes=true;render("rear-power-confirm-yes",&m,&u);u.confirm_yes=false;
 u.screen=HOME;u.cursor=0;u.show_hidden=true;u.hidden_visible[1]=true;render("show-hidden",&m,&u);
 u.cursor=m.stock;render("home-stock-selected",&m,&u);
 for(int y=228;y<240;y++)for(int x=204;x<320;x++)assert(pixels[y*320+x]==atb_theme((unsigned)u.skin).bg);
 u.cursor=12;u.hidden_visible[12]=true;render("nested-and-hidden",&m,&u);
 assert(pixels[132*320+279]==NESTED_MARK_COLOR&&pixels[132*320+294]==HIDDEN_MARK_COLOR);
 u.saved.fixed=0;render("nested-and-hidden-auto",&m,&u);
 strcpy(m.row[12].label,"VERY LONG MOD LABEL TEST");u.saved.fixed=1;render("nested-hidden-long-label",&m,&u);
 assert(pixels[132*320+279]==NESTED_MARK_COLOR&&pixels[132*320+294]==HIDDEN_MARK_COLOR);
 farewell(0,1,"VERY LONG MOD LABEL TEST");capture("farewell-long-name");unsigned accents=0;for(int y=82;y<96;y++)for(int x=0;x<320;x++)if(pixels[y*320+x]==c.accent)accents++;assert(accents>0);
 farewell(0,1,"SAMPQOL");capture("farewell-mod");farewell(13,1,"SAMPQOL");capture("farewell-monochrome");struct skin mono=atb_theme(13);unsigned muted=0;for(int y=108;y<122;y++)for(int x=0;x<320;x++)if(pixels[y*320+x]==mono.muted)muted++;assert(muted>0&&mono.muted!=mono.accent);farewell(0,0,"STOCK MPC");capture("farewell-stock");assert(pixels[0]==c.bg&&pixels[82*320+160]==c.bg);
 puts("Native exact-renderer FIXED/AUTO geometry, two-entry final/whole page and 13 preview screens PASS");return 0;
}
