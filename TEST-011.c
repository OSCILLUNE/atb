/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "atb_ui.h"
#include "prefs_io.h"
#define ATB_ERASE_TEST 1
#include "remove_mod.h"
#include "transition.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
static void file(const char*name,const char*contents){FILE*f=fopen(name,"w");assert(f);fputs(contents,f);assert(fclose(f)==0);}
int main(void){
 struct menu m;assert(!load_menu("selector-14-qa.cfg",&m)&&m.count==14&&m.stock==13);
 int c=0;
 assert(atb_page_count(&m,1)==3&&atb_page_count(&m,0)==2);
 assert(!atb_page_event(ATB_BUTTON_ON,ATB_PLUS,127,&m,&c,1)&&c==5);
 assert(atb_page_event(ATB_PAD_ON,37,127,&m,&c,1)==6);
 assert(!atb_page_event(ATB_BUTTON_ON,ATB_PLUS,127,&m,&c,1)&&c==10);
 assert(atb_page_event(ATB_PAD_ON,82,127,&m,&c,1)==14);
 assert(atb_page_event(ATB_PAD_ON,40,127,&m,&c,1)==0);
 assert(atb_page_event(ATB_BUTTON_ON,ATB_DATA_PRESS,127,&m,&c,1)==11);
 assert(atb_page_event(ATB_BUTTON_ON,ATB_PLAY,127,&m,&c,1)==0);
 assert(!atb_page_event(ATB_BUTTON_ON,ATB_PLUS,127,&m,&c,1)&&c==0);
 assert(!atb_page_event(ATB_BUTTON_ON,ATB_MINUS,127,&m,&c,0)&&c==7);
 c=0;assert(!atb_page_event(ATB_BUTTON_ON,ATB_PAD_BANK,127,&m,&c,0)&&c==7);assert(!atb_page_event(ATB_BUTTON_ON,ATB_PAD_BANK,127,&m,&c,0)&&c==0);assert(!atb_page_event(ATB_BUTTON_ON,ATB_PAD_BANK,127,&m,&c,1)&&c==5);assert(!atb_page_event(ATB_BUTTON_ON,ATB_PAD_BANK,127,&m,&c,1)&&c==10);assert(!atb_page_event(ATB_BUTTON_ON,ATB_PAD_BANK,127,&m,&c,1)&&c==0);
 assert(atb_nested(&m.row[12])&&!atb_nested(&m.row[0]));
 assert(atb_timeout_remaining(20,false,19999)==1&&atb_timeout_remaining(20,false,20000)==0);
 assert(atb_timeout_remaining(0,false,30000)==-1&&atb_timeout_remaining(20,true,30000)==-1);
 struct transition t={0};assert(atb_transition_arm(&t,m.stock+1,1000));assert(!atb_transition_ready(&t,1799));assert(atb_transition_ready(&t,1800)==14);assert(atb_transition_ready(&t,1800)==14);
 struct prefs p=atb_defaults(),q={0};assert(p.fixed==1&&p.timeout==20);
 assert(!prefs_parse("ATB1 0 17 7 0\n",&q)&&q.skin==17&&q.lights==0&&q.timeout==0);
 assert(prefs_parse("ATB1 0 99 7 20\n",&q)<0);
 assert(prefs_parse("ATB1 0 1 7 61\n",&q)<0);
 struct prefs legacy;assert(!prefs_parse("ATB1 1 4 5 17\n",&legacy)&&legacy.timeout==15&&legacy.lights==0);assert(!prefs_parse("ATB1 1 4 5 18\n",&legacy)&&legacy.timeout==20);assert(!prefs_parse("ATB1 1 4 5 58\n",&legacy)&&legacy.timeout==60);
 char temp[]="/tmp/atb011-test.XXXXXX";char*dir=mkdtemp(temp);assert(dir);
 char root[PATH_MAX];assert(realpath(dir,root));
 assert(chdir(root)==0);assert(mkdir("sampleboot",0700)==0);
 assert(mkdir("sampleboot/qa-remove-list",0700)==0);file("sampleboot/qa-remove-list/autorun.sh","list-marker\n");
 assert(mkdir("sampleboot/qa-delete-files",0700)==0);file("sampleboot/qa-delete-files/autorun.sh","trash-marker\n");
 assert(mkdir("sampleboot/shared",0700)==0);file("sampleboot/shared/one.sh","x");file("sampleboot/shared/two.sh","x");
 assert(mkdir("sampleboot/qa-nested",0700)==0);assert(mkdir("sampleboot/qa-nested/subfolder",0700)==0);file("sampleboot/qa-nested/subfolder/autorun.sh","x");
 assert(symlink("sampleboot/shared","linked")==0);
 assert(symlink("../linked","sampleboot/symlinked")==0);
 const char*cfg="# ORIGINAL COMMENT\nQA LIST|sampleboot/qa-remove-list/autorun.sh|start-stock\nQA FILES|sampleboot/qa-delete-files/autorun.sh|start-stock\nSHARED ONE|sampleboot/shared/one.sh|start-stock\nSHARED TWO|sampleboot/shared/two.sh|start-stock\nNESTED|sampleboot/qa-nested/subfolder/autorun.sh|start-stock\nBAD LINK|sampleboot/symlinked/one.sh|start-stock\nSTOCK|-|stock\n";
 file("sampleboot/selector.cfg",cfg);file("runtime",cfg);
 char config[PATH_MAX],runtime[PATH_MAX],prefs[PATH_MAX];snprintf(config,sizeof config,"%s/sampleboot/selector.cfg",root);snprintf(runtime,sizeof runtime,"%s/runtime",root);snprintf(prefs,sizeof prefs,"%s/sampleboot/atb-settings.conf",root);
 assert(!prefs_save(prefs,&q));struct prefs saved;prefs_load(prefs,&saved);assert(saved.skin==17&&saved.timeout==0);
 assert(load_menu(config,&m)==0&&m.count==7);
 assert(atb_remove_entry(&m,m.stock,0,root,config,runtime)==-1);
 assert(atb_remove_entry(&m,2,1,root,config,runtime)==-1); /* shared */
 assert(atb_remove_entry(&m,5,1,root,config,runtime)==-1); /* symlink */
 assert(atb_remove_entry(&m,0,0,root,config,runtime)==0&&m.count==6);
 assert(access("sampleboot/qa-remove-list/autorun.sh",F_OK)==0); /* list-only leaves files */
 assert(atb_remove_entry(&m,0,1,root,config,runtime)==0&&m.count==5);
 assert(access("sampleboot/qa-delete-files",F_OK)<0);assert(access("sampleboot/.atb-trash",F_OK)<0);
 struct menu check;assert(!load_menu(config,&check)&&atb_same_menu(&m,&check));assert(!load_menu(runtime,&check)&&atb_same_menu(&m,&check));
 assert(atb_remove_entry(&m,2,1,root,config,runtime)==-1&&m.count==5); /* nested erase must refuse */
 assert(access("sampleboot/qa-nested/subfolder/autorun.sh",F_OK)==0);
 assert(atb_remove_entry(&m,2,0,root,config,runtime)==0&&m.count==4); /* list-only is safe */
 assert(access("sampleboot/qa-nested/subfolder/autorun.sh",F_OK)==0);
 FILE*f=fopen(config,"r");char line[128];assert(f&&fgets(line,sizeof line,f)&&!strcmp(line,"# ORIGINAL COMMENT\n"));fclose(f);
 printf("PAGINATION 14 rows; deliberate stock 800MS; guard/timeout; prefs; ERASE list/permanent/shared/symlink/STOCK/nested; exact config comments PASS\n");
 printf("Temporary test root: %s\n",root);
 return 0;
}
