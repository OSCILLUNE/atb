/* Private synthetic fixture only; exact hidden row identity and mapping. */
#define _GNU_SOURCE
#include "visibility.h"
#include "mpc_midi.h"
#include <assert.h>
static void file(const char*path,const char*data){FILE*f=fopen(path,"w");assert(f);fputs(data,f);fclose(f);}
int main(void){
 struct menu m,view;assert(!load_menu("selector-14-qa.cfg",&m)&&m.count==14);
 char temp[]="/tmp/atb013-visibility.XXXXXX";assert(mkdtemp(temp));char root[PATH_MAX];assert(realpath(temp,root));assert(!chdir(root));assert(!mkdir("sampleboot",0700));
 char hidden_path[PATH_MAX];assert(atb_hidden_path(root,hidden_path));
 struct atb_hidden h={0},loaded;assert(!atb_hidden_load(hidden_path,&m,&loaded));
 h.rows[0]=h.rows[7]=h.rows[m.stock]=true;assert(!atb_hidden_save(hidden_path,&m,&h));assert(!atb_hidden_load(hidden_path,&m,&loaded));
 assert(loaded.rows[0]&&loaded.rows[7]&&!loaded.rows[m.stock]);
 int map[MENU_MAX];bool markers[MENU_MAX];atb_visibility_view(&m,&loaded,false,&view,map,markers);
 assert(view.count==12&&view.stock==11&&map[0]==1&&map[6]==8&&map[11]==13);
 int c=0;assert(atb_page_event(ATB_BUTTON_ON,ATB_DATA_PRESS,127,&view,&c,0)==1&&map[0]==1);
 atb_visibility_view(&m,&loaded,true,&view,map,markers);
 assert(view.count==14&&view.stock==13&&markers[0]&&markers[7]&&!markers[13]);
 assert(atb_view_cursor(&view,map,8,0)==8);
 struct menu replaced=m;strcpy(replaced.row[0].label,"NEW IDENTITY");
 assert(!atb_hidden_load(hidden_path,&replaced,&h)&&!h.rows[0]&&h.rows[7]);
 loaded.rows[0]=false;assert(!atb_hidden_save(hidden_path,&m,&loaded));assert(!atb_hidden_load(hidden_path,&m,&h)&&!h.rows[0]&&h.rows[7]);
 file(hidden_path,"not a valid header\n");assert(atb_hidden_load(hidden_path,&m,&h)<0);
 assert(!unlink(hidden_path));file("target","unchanged");assert(!symlink("../target",hidden_path));assert(atb_hidden_load(hidden_path,&m,&h)<0&&atb_hidden_save(hidden_path,&m,&loaded)<0);
 char line[20];FILE*f=fopen("target","r");assert(f&&fgets(line,sizeof line,f)&&!strcmp(line,"unchanged"));fclose(f);
 puts("Visibility: persistent exact identity; stock not hidden; filtered canonical mapping; show/unhide; stale identity ignored; invalid/symlink refused PASS");
 return 0;
}
