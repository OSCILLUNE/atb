#define _GNU_SOURCE
#include "atb_ui.h"
#include "visibility.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
static void file(const char*path,const char*data){FILE*f=fopen(path,"w");assert(f);fputs(data,f);fclose(f);}
int main(void){
 struct prefs p;
 const char*bad[]={"ATB1 4294967296 0 0 20\n","ATB1 1 4294967296 0 20\n","ATB1 1 0 4294967296 20\n","ATB1 1 0 0 4294967316\n","ATB1 9999999999999999999999999 0 0 20\n","ATB1 -1 0 0 20","ATB11 0 0 20","ATB1 1 0 0 20 extra","ATB1 1+0 0 20"};
 for(size_t i=0;i<sizeof bad/sizeof *bad;i++)assert(prefs_parse(bad[i],&p)<0);
 assert(!prefs_parse("ATB1 1 17 7 19\n",&p)&&p.skin==17&&p.lights==0&&p.timeout==20);
 char tmp[]="/tmp/atb-cfg-guards.XXXXXX";assert(mkdtemp(tmp));assert(!chdir(tmp));
 file("good","MOD|sampleboot/mod/autorun.sh|start-stock\nSTOCK|-|stock\n");
 struct menu m;assert(!load_menu("good",&m));
 assert(!symlink("good","linked"));assert(load_menu("linked",&m)<0);
 assert(!mkfifo("fifo",0600));assert(load_menu("fifo",&m)<0);
 file("alias","MOD ONE|sampleboot/mod/autorun.sh|start-stock\nMOD TWO|SAMPLEBOOT/MOD/AUTORUN.SH|start-stock\nSTOCK|-|stock\n");
 assert(load_menu("alias",&m)<0);
 assert(!atb_safe_path("sampleboot/mod./autorun.sh")&&!atb_safe_path("sampleboot/mod/autorun.sh.")&&!atb_safe_path("sampleboot/mod /autorun.sh"));
 file("blank"," - |sampleboot/mod/autorun.sh|start-stock\nSTOCK|-|stock\n");assert(load_menu("blank",&m)<0);
 FILE*f=fopen("large","w");assert(f);for(int i=0;i<33000;i++)fputs("#\n",f);fputs("STOCK|-|stock\n",f);fclose(f);assert(load_menu("large",&m)<0);
 assert(!load_menu("good",&m));struct atb_hidden h;
 file("hidden","ATBH1\nMALFORMED|ROW\n");assert(atb_hidden_load("hidden",&m,&h)<0);
 file("hidden","ATBH1\nSTALE|sampleboot/stale/autorun.sh|start-stock\n");assert(!atb_hidden_load("hidden",&m,&h)&&!h.rows[0]);
 puts("Overflow prefs, malformed separators/trailing fields, FIFO/symlink/oversized menu, case-folded FAT aliases, invalid hidden rows rejected; legacy valid settings and stale exact row preserved PASS");
}
