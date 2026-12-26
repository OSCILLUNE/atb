/* Synthetic isolated directory only. Never references a real SD. */
#define _GNU_SOURCE
#define ATB_ERASE_TEST 1
#include "remove_mod.h"
#include <assert.h>
static void file(const char*path,const char*data){FILE*f=fopen(path,"w");assert(f);assert(fputs(data,f)>=0);assert(!fclose(f));}
static void dir(const char*path){assert(!mkdir(path,0700));}
static void mod(const char*name){char path[256];snprintf(path,sizeof path,"sampleboot/%s",name);dir(path);snprintf(path,sizeof path,"sampleboot/%s/autorun.sh",name);file(path,"dummy launcher\n");}
static int row(struct menu*m,const char*label){for(int i=0;i<m->count;i++)if(!strcmp(m->row[i].label,label))return i;return -1;}
static bool backup_present(void){
 DIR*d=opendir("sampleboot");assert(d);struct dirent*de;bool found=false;
 while((de=readdir(d)))if(!strncmp(de->d_name,".atb-config-backup.",19)){
  found=true;
 }
 closedir(d);return found;
}
int main(void){
 char tmp[]="/tmp/atb013-erase.XXXXXX";assert(mkdtemp(tmp));char root[PATH_MAX];assert(realpath(tmp,root));assert(!chdir(root));
 dir("sampleboot");dir("outside");file("outside/marker","preserve outside\n");
 mod("qa-good");dir("sampleboot/qa-good/assets");file("sampleboot/qa-good/assets/frame.bin","fake");
 for(unsigned i=0;i<500;i++){char path[128];snprintf(path,sizeof path,"sampleboot/qa-good/assets/f%03u.bin",i);file(path,"dummy");}
 mod("qa-list");mod("qa-symlink");assert(!symlink("../../outside","sampleboot/qa-symlink/link"));
 mod("qa-hardlink");assert(!link("outside/marker","sampleboot/qa-hardlink/hardlink"));
 mod("qa-fifo");assert(!mkfifo("sampleboot/qa-fifo/pipe",0600));
 mod("qa-private");dir("sampleboot/qa-private/projects");file("sampleboot/qa-private/projects/my-session","preserve");
 mod("qa-shared");dir("sampleboot/qa-shared/alternative");file("sampleboot/qa-shared/alternative/autorun.sh","dummy");
 mod("projects");mod("qa-partial");file("sampleboot/qa-partial/second","one");file("sampleboot/qa-partial/third","two");
 const char*cfg="# exact comment\nGOOD|sampleboot/qa-good/autorun.sh|start-stock\nLIST|sampleboot/qa-list/autorun.sh|start-stock\nSYMLINK|sampleboot/qa-symlink/autorun.sh|start-stock\nHARDLINK|sampleboot/qa-hardlink/autorun.sh|start-stock\nFIFO|sampleboot/qa-fifo/autorun.sh|start-stock\nPRIVATE|sampleboot/qa-private/autorun.sh|start-stock\nSHARED ONE|sampleboot/qa-shared/autorun.sh|start-stock\nSHARED TWO|sampleboot/qa-shared/alternative/autorun.sh|start-stock\nPROJECTS|sampleboot/projects/autorun.sh|start-stock\nPARTIAL|sampleboot/qa-partial/autorun.sh|start-stock\nSTOCK|-|stock\n";
 file("sampleboot/selector.cfg",cfg);file("runtime",cfg);
 char config[PATH_MAX],runtime[PATH_MAX];snprintf(config,sizeof config,"%s/sampleboot/selector.cfg",root);snprintf(runtime,sizeof runtime,"%s/runtime",root);
 struct menu m,check;assert(!load_menu(config,&m));const char*rejected[]={"SYMLINK","HARDLINK","FIFO","PRIVATE","SHARED ONE","SHARED TWO","PROJECTS","STOCK"};
 for(size_t i=0;i<sizeof rejected/sizeof*rejected;i++){
  int idx=row(&m,rejected[i]);assert(idx>=0);assert(atb_remove_entry(&m,idx,1,root,config,runtime)==-1);
  assert(!load_menu(config,&check)&&atb_same_menu(&m,&check)&&!backup_present());
 }
 char raw[ATB_CONFIG_LIMIT];size_t nr=0;assert(!atb_read_config(config,raw,&nr)&&nr==strlen(cfg)&&!memcmp(raw,cfg,nr));
 assert(atb_remove_entry(&m,row(&m,"GOOD"),1,root,config,runtime)==0);
 assert(access("sampleboot/qa-good",F_OK)<0);assert(!backup_present());assert(access("sampleboot/.atb-trash",F_OK)<0);
 assert(atb_remove_entry(&m,row(&m,"LIST"),0,root,config,runtime)==0&&!backup_present());assert(access("sampleboot/qa-list/autorun.sh",F_OK)==0);
 dir("sampleboot/.atb-trash");file("sampleboot/.atb-trash/old","historical");
 atb_test_unlink_budget=1;
 assert(atb_remove_entry(&m,row(&m,"PARTIAL"),1,root,config,runtime)==1);
 assert(row(&m,"PARTIAL")==-1&&access("sampleboot/qa-partial",F_OK)==0&&!backup_present());
 assert(!load_menu(config,&check)&&atb_same_menu(&m,&check));assert(!load_menu(runtime,&check)&&atb_same_menu(&m,&check));
 assert(access("outside/marker",F_OK)==0&&access("sampleboot/qa-private/projects/my-session",F_OK)==0&&access("sampleboot/.atb-trash/old",F_OK)==0);
 puts("Permanent erase: 500-file directory, no stale backups, list-only, shared/reserved/symlink/hardlink/FIFO/protected subtree refusal, partial failure leaves entry removed, old trash/outside unchanged PASS");
 return 0;
}
