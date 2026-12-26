/* Private synthetic fsync fault-injection. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <stdarg.h>
static unsigned dir_syncs;static int fail_sync,fail_runtime,allocation_blocked,new_allocation_attempts;
static int qa_renameat(int a,const char*b,int c,const char*d){
 if(fail_runtime&&!strcmp(d,"runtime")){allocation_blocked=1;errno=ENOSPC;return -1;}
 return renameat(a,b,c,d);
}
static int qa_openat(int fd,const char*name,int flags,...){
 if(flags&O_CREAT){
  if(allocation_blocked){new_allocation_attempts++;errno=ENOSPC;return -1;}
  va_list args;va_start(args,flags);mode_t mode=(mode_t)va_arg(args,int);va_end(args);
  return openat(fd,name,flags,mode);
 }
 return openat(fd,name,flags);
}
static int qa_fsync(int fd){struct stat st;if(!fstat(fd,&st)&&S_ISDIR(st.st_mode)){dir_syncs++;if((int)dir_syncs==fail_sync){errno=EIO;return -1;}}return fsync(fd);}
#define fsync qa_fsync
#define renameat qa_renameat
#define openat qa_openat
#include "remove_mod.h"
#undef fsync
#undef renameat
#undef openat
static void file(const char*path,const char*data){FILE*f=fopen(path,"w");assert(f);fputs(data,f);fclose(f);}
int main(void){
 char tmp[]="/tmp/atb-erase-durable.XXXXXX",root[PATH_MAX],cfg[PATH_MAX],run[PATH_MAX];assert(mkdtemp(tmp));assert(realpath(tmp,root));assert(!chdir(root));
 assert(!mkdir("sampleboot",0700)&&!mkdir("sampleboot/mod",0700));file("sampleboot/mod/autorun.sh","dummy synthetic file");
 const char*text="MOD|sampleboot/mod/autorun.sh|start-stock\nSTOCK|-|stock\n";
 file("sampleboot/selector.cfg",text);file("runtime",text);
 snprintf(cfg,sizeof cfg,"%s/sampleboot/selector.cfg",root);snprintf(run,sizeof run,"%s/runtime",root);
 struct menu m,check;assert(!load_menu(cfg,&m));
 for(int fail=1;fail<=2;fail++){
  dir_syncs=0;fail_sync=fail;assert(atb_remove_entry(&m,0,1,root,cfg,run)==-1);
  assert(!load_menu(cfg,&check)&&atb_same_menu(&m,&check)&&!load_menu(run,&check)&&atb_same_menu(&m,&check));
  assert(access("sampleboot/mod/autorun.sh",F_OK)==0);assert(dir_syncs>=(unsigned)fail);
 }
 /* Simulate the card being unable to allocate after runtime commit fails.
    Existing already-synced backup must restore without another allocation. */
 dir_syncs=0;fail_sync=0;fail_runtime=1;allocation_blocked=0;
 assert(atb_remove_entry(&m,0,1,root,cfg,run)==-1&&new_allocation_attempts==0);
 assert(!load_menu(cfg,&check)&&atb_same_menu(&m,&check)&&!load_menu(run,&check)&&atb_same_menu(&m,&check));
 assert(access("sampleboot/mod/autorun.sh",F_OK)==0);
 fail_runtime=0;allocation_blocked=0;
 dir_syncs=0;fail_sync=0;
 assert(atb_remove_entry(&m,0,1,root,cfg,run)==0&&m.count==1&&access("sampleboot/mod",F_OK)<0);
 assert(dir_syncs>=3);
 assert(!mkdir("sampleboot/mod",0700));file("sampleboot/mod/autorun.sh","dummy synthetic file");file("sampleboot/selector.cfg",text);file("runtime",text);
 assert(!load_menu(cfg,&m));dir_syncs=0;fail_sync=3;
 assert(atb_remove_entry(&m,0,1,root,cfg,run)==1&&m.count==1&&access("sampleboot/mod",F_OK)<0);
 assert(!load_menu(cfg,&check)&&atb_same_menu(&m,&check)&&!load_menu(run,&check)&&atb_same_menu(&m,&check));
 puts("Erase durability: backup+canonical directory sync failure before unlink refuses/rolls back; ENOSPC rollback without allocation, success uses >=3 directory fsyncs PASS");
}
