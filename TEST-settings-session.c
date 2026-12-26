/* Private session-skin regression; synthetic settings file only. */
#define ATB_RENDER_TEST 1
#include "selector.c"
#include <assert.h>
static uint32_t pixels[320*240];uint32_t*hw_fb=pixels;int hw_stride=320,hw_screen_failed=0,hw_screen_retry_pending=0;
void hw_screen_flush(int a,int b,int c,int d){(void)a;(void)b;(void)c;(void)d;}int atb_music_state(void){return MUSIC_OFF;}
int main(void){
 char tmp[]="/tmp/atb-settings-session.XXXXXX";int fd=mkstemp(tmp);assert(fd>=0);close(fd);unlink(tmp);
 struct ui u={0};u.saved=atb_defaults();u.draft=u.saved;u.skin=11; /* from Player/K3, not persisted */
 settings_open(&u);assert(u.skin==11&&u.saved.skin==0);
 u.row=SET_LAYOUT;begin_setting_edit(&u);change_setting(&u,1);assert(!save_setting_edit(&u,tmp)&&u.skin==11&&u.saved.skin==0&&u.saved.fixed==0);
 struct prefs p;prefs_load(tmp,&p);assert(p.skin==0&&p.fixed==0);
 u.row=SET_TIMEOUT;begin_setting_edit(&u);change_setting(&u,1);cancel_edit(&u);assert(u.skin==11&&u.saved.timeout==20);
 u.row=SET_SKIN;begin_setting_edit(&u);assert(u.draft.skin==11);change_setting(&u,1);assert(u.skin==12);cancel_edit(&u);assert(u.skin==11&&u.saved.skin==0);
 begin_setting_edit(&u);assert(!save_setting_edit(&u,tmp));prefs_load(tmp,&p);assert(p.skin==11&&p.fixed==0&&p.timeout==20);
 u.skin=4;settings_open(&u);u.row=SET_TIMEOUT;begin_setting_edit(&u);change_setting(&u,1);assert(!save_setting_edit(&u,tmp)&&u.skin==4);prefs_load(tmp,&p);assert(p.skin==11&&p.timeout==25&&p.fixed==0);
 unlink(tmp);puts("Session skin survives opening Settings and unrelated saves; explicit SKIN save only; canceled skin edit restores session preview PASS");
}
