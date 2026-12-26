/* Synthetic directory-sync failure; never real SD. */
#define _GNU_SOURCE
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int directory_syncs, fail_dir;
static int qa_fsync(int fd){struct stat st;if(!fstat(fd,&st)&&S_ISDIR(st.st_mode)){directory_syncs++;if(fail_dir){errno=EIO;return -1;}}return fsync(fd);}
#define fsync qa_fsync
#include "prefs_io.h"
#include "visibility.h"
#undef fsync
int main(void){
 char tmp[]="/tmp/atb011-prefs-sync.XXXXXX";assert(mkdtemp(tmp));assert(!chdir(tmp));
 struct prefs p=atb_defaults();p.timeout=25;
 assert(!prefs_save("prefs",&p)&&directory_syncs==1);
 struct prefs check; prefs_load("prefs",&check);assert(check.timeout==25);
 fail_dir=1;p.timeout=30;
 assert(prefs_save("prefs",&p)<0&&directory_syncs==2); /* No durable success falsely reported. */
 fail_dir=0;assert(!prefs_save("prefs",&p)&&directory_syncs==3);
 struct menu m={.count=2,.stock=1};m.row[0].mode=START_STOCK;
 strcpy(m.row[0].label,"MOD");strcpy(m.row[0].path,"sampleboot/mod/autorun.sh");
 m.row[1].mode=STAY_STOCK;strcpy(m.row[1].label,"STOCK");strcpy(m.row[1].path,"-");
 struct atb_hidden h={0};h.rows[0]=true;
 assert(!atb_hidden_save("hidden",&m,&h)&&directory_syncs==4);
 fail_dir=1;h.rows[0]=false;
 assert(atb_hidden_save("hidden",&m,&h)<0&&directory_syncs==5);
 fail_dir=0;assert(!atb_hidden_save("hidden",&m,&h)&&directory_syncs==6);
 assert(!atb_hidden_load("hidden",&m,&h)&&!h.rows[0]);
 puts("Preferences and hidden state: parent directory fsync enforced, fault reported as failed/uncertain, successful retry PASS");
}
