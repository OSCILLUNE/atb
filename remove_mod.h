/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_REMOVE_MOD_H
#define ATB_REMOVE_MOD_H
#include "menu.h"
#include "atb_atomic_io.h"
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <unistd.h>
enum { ATB_CONFIG_LIMIT=64*1024 };
static int atb_same_menu(const struct menu*a,const struct menu*b){
 if(a->count!=b->count||a->stock!=b->stock)return 0;
 for(int i=0;i<a->count;i++)if(a->row[i].mode!=b->row[i].mode||strcmp(a->row[i].label,b->row[i].label)||strcmp(a->row[i].path,b->row[i].path))return 0;
 return 1;
}
static int atb_dir(const char*p){struct stat st;return lstat(p,&st)==0&&S_ISDIR(st.st_mode)&&!S_ISLNK(st.st_mode);}
static int atb_regular(const char*p){struct stat st;return lstat(p,&st)==0&&S_ISREG(st.st_mode)&&!S_ISLNK(st.st_mode);}
static int atb_read_config_fd(int fd,char*buf,size_t*size){
 if(fd<0)return -1;
 struct stat st;size_t n=0;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>=ATB_CONFIG_LIMIT){close(fd);return -1;}
 while(n<(size_t)st.st_size){
  ssize_t got=read(fd,buf+n,(size_t)st.st_size-n);
  if(got<0&&errno==EINTR)continue;
  if(got<=0){close(fd);return -1;}n+=(size_t)got;
 }
 char extra;ssize_t last;do{last=read(fd,&extra,1);}while(last<0&&errno==EINTR);if(last!=0){close(fd);return -1;}
 close(fd);if(memchr(buf,0,n))return -1;
 *size=n;return 0;
}
static int atb_read_config(const char*path,char*buf,size_t*size){return atb_read_config_fd(open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC),buf,size);}
static int atb_read_config_at(int parent,const char*leaf,char*buf,size_t*size){return atb_read_config_fd(openat(parent,leaf,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC),buf,size);}
static int atb_file_temp(const char*prefix,char path[PATH_MAX],const char*data,size_t size){
 int n=snprintf(path,PATH_MAX,"%s.XXXXXX",prefix);
 if(n<0||n>=PATH_MAX)return -1;
 int fd=mkstemp(path);if(fd<0){path[0]=0;return -1;}
 size_t pos=0;int ok=1;
 while(pos<size){
  ssize_t wrote=write(fd,data+pos,size-pos);
  if(wrote<0&&errno==EINTR)continue;
  if(wrote<=0){ok=0;break;}pos+=(size_t)wrote;
 }
 if(fsync(fd)!=0)ok=0;
 if(close(fd)!=0)ok=0;
 if(!ok){unlink(path);path[0]=0;return -1;}
 return 0;
}
static int atb_fresh_config_at(int parent,const char*leaf,const struct menu*m,const char*raw,size_t len){
 struct menu current;char buffer[ATB_CONFIG_LIMIT];size_t n=0;
 return atb_regular_at(parent,leaf)&&load_menu_at(parent,leaf,&current)==0&&atb_same_menu(m,&current)&&
  atb_read_config_at(parent,leaf,buffer,&n)==0&&n==len&&!memcmp(raw,buffer,n);
}
/* Only one exclusively referenced dedicated mod under sampleboot can be erased.
 * No general-purpose/shared/hidden directory, STOCK or symlink. */
static int atb_dedicated_folder(const struct menu*m,int index,const char*root,int bootfd,char folder[PATH_MAX],char component[MENU_PATH_MAX+1]){
 const char*path=m->row[index].path;
 if(strncmp(path,"sampleboot/",11)||!atb_target_available(m,index,root))return -1;
 const char*name=path+11,*slash=strchr(name,'/');
 if(!slash||slash==name||name[0]=='.')return -1;
 /* A nested launcher does not prove its top-level parent is exclusively
  * owned by the selected mod. Refuse recursive ERASE of nested launchers;
  * REMOVE FROM LIST/HIDE remain available. */
 if(strchr(slash+1,'/'))return -1;
 size_t n=(size_t)(slash-name);if(n>MENU_PATH_MAX)return -1;
 memcpy(component,name,n);component[n]=0;
 static const char*const protected_names[]={"sampleboot","atb","antonio","stock","root","samples","sample","projects","project","recordings","music","sounds","audio","samplepacks","packs","media","content","data","shared","common","system","config","settings","boot","autorun","library","roms","bios","firmware","backup","backups","downloads","exports"};
 for(size_t i=0;i<sizeof protected_names/sizeof *protected_names;i++)if(!strcasecmp(component,protected_names[i]))return -1;
 const char*leaf=strrchr(path,'/');if(!leaf||strcasecmp(leaf+1,"autorun.sh"))return -1;
 size_t prefix=11+n;
 for(int i=0;i<m->count;i++)if(i!=index&&!strncasecmp(m->row[i].path,path,prefix)&&(m->row[i].path[prefix]=='/'||m->row[i].path[prefix]==0))return -1;
 struct stat selected;
 if(fstatat(bootfd,component,&selected,AT_SYMLINK_NOFOLLOW)||!S_ISDIR(selected.st_mode))return -1;
 /* FAT short-name aliases and case variants may identify the same directory
  * even if their spelling differs. A second entry sharing it blocks ERASE. */
 for(int i=0;i<m->count;i++)if(i!=index&&m->row[i].mode!=STAY_STOCK){
  const char*other=m->row[i].path;
  if(strncasecmp(other,"sampleboot/",11))continue;
  const char*start=other+11,*end=strchr(start,'/');
  if(!end||end==start||(size_t)(end-start)>MENU_PATH_MAX)continue;
  char top[MENU_PATH_MAX+1];size_t len=(size_t)(end-start);
  memcpy(top,start,len);top[len]=0;struct stat st;
  if(fstatat(bootfd,top,&st,AT_SYMLINK_NOFOLLOW)==0&&S_ISDIR(st.st_mode)&&
     st.st_dev==selected.st_dev&&st.st_ino==selected.st_ino)return -1;
 }
 int z=snprintf(folder,PATH_MAX,"%s/sampleboot/%s",root,component);
 return z>0&&z<PATH_MAX&&atb_dir(folder)?0:-1;
}
/* Refuse hard-linked regular files, symlinks, special files, foreign mounts,
 * deep trees and excessive counts. No following links or path concatenation.
 * Every unlinked directory/file is checked against its parent FD immediately
 * before unlink, and directory identities are verified across openat. */
enum { ATB_ERASE_MAX_DEPTH=64, ATB_ERASE_MAX_ENTRIES=250000 };
static int atb_same_inode(const struct stat*a,const struct stat*b){
 return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&((a->st_mode&S_IFMT)==(b->st_mode&S_IFMT));
}
static int atb_checked_dir_open(int parent,const char*name,const struct stat*expected){
 int fd=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 struct stat st;
 if(fd<0)return -1;
 if(fstat(fd,&st)||!atb_same_inode(expected,&st)){close(fd);errno=ESTALE;return -1;}
 return fd;
}
#ifdef ATB_ERASE_TEST
static int atb_test_unlink_budget=-1;
#endif
static int atb_unlink_checked(int parent,const char*name,const struct stat*expected,int flags){
 struct stat st;
 if(fstatat(parent,name,&st,AT_SYMLINK_NOFOLLOW)||!atb_same_inode(expected,&st)||(!flags&&st.st_nlink!=1)){errno=ESTALE;return -1;}
#ifdef ATB_ERASE_TEST
 if(atb_test_unlink_budget==0){errno=EIO;return -1;}
 if(atb_test_unlink_budget>0)atb_test_unlink_budget--;
#endif
 return unlinkat(parent,name,flags);
}
static bool atb_protected_child_dir(const char*name){
 static const char*const protected_dirs[]={"projects","project","samples","sample","recordings","user","userdata","user-data","shared","common","system","stock","root","firmware","backups","backup"};
 for(size_t i=0;i<sizeof protected_dirs/sizeof *protected_dirs;i++)if(!strcasecmp(name,protected_dirs[i]))return true;
 return false;
}
static int atb_tree_walk(int fd,dev_t device,unsigned depth,size_t*count,bool erase);
static int atb_tree_child(int fd,const char*name,dev_t device,unsigned depth,size_t*count,bool erase){
 if(++*count>ATB_ERASE_MAX_ENTRIES){errno=EOVERFLOW;return -1;}
 struct stat st;
 if(fstatat(fd,name,&st,AT_SYMLINK_NOFOLLOW))return -1;
 if(st.st_dev!=device){errno=EXDEV;return -1;}
 if(S_ISDIR(st.st_mode)){
  if(atb_protected_child_dir(name)){errno=EPERM;return -1;}
  int child=atb_checked_dir_open(fd,name,&st);if(child<0)return -1;
  int sub=atb_tree_walk(child,device,depth+1,count,erase),e=errno;close(child);errno=e;
  if(sub<0||(erase&&atb_unlink_checked(fd,name,&st,AT_REMOVEDIR)))return -1;
 }else if(S_ISREG(st.st_mode)&&st.st_nlink==1){
  if(depth>0&&!strcasecmp(name,"autorun.sh")){errno=EPERM;return -1;}
  if(erase&&atb_unlink_checked(fd,name,&st,0))return -1;
 }else{errno=EPERM;return -1;}
 return 0;
}
static int atb_tree_walk(int fd,dev_t device,unsigned depth,size_t*count,bool erase){
 if(depth>ATB_ERASE_MAX_DEPTH){errno=EOVERFLOW;return -1;}
 enum{ BATCH=64 };
 /* Keep bounded batches of names, close the iterator, then unlink. */
 char (*batch)[NAME_MAX+1]=erase?malloc(BATCH*sizeof *batch):NULL;
 if(erase&&!batch)return -1;
 int rc=0;
 for(;;){
  int scan=openat(fd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
  if(scan<0){rc=-1;break;}
  DIR*dir=fdopendir(scan);if(!dir){close(scan);rc=-1;break;}
  struct dirent*de;unsigned used=0;
  for(;;){
   errno=0;de=readdir(dir);if(!de){if(errno)rc=-1;break;}
   if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;
   if(erase){
    if(strlen(de->d_name)>NAME_MAX){errno=EOVERFLOW;rc=-1;break;}
    strcpy(batch[used++],de->d_name);
    if(used==BATCH)break;
   }else if(atb_tree_child(fd,de->d_name,device,depth,count,false)){rc=-1;break;}
  }
  int e=errno;closedir(dir);errno=e;
  if(rc||!erase||!used)break;
  for(unsigned i=0;i<used;i++)if(atb_tree_child(fd,batch[i],device,depth,count,true)){rc=-1;break;}
  if(rc)break;
 }
 int e=errno;free(batch);errno=e;return rc;
}
static int atb_preflight_tree(int bootfd,const char*component,int*childfd,struct stat*st){
 struct stat parent;
 if(fstat(bootfd,&parent)||fstatat(bootfd,component,st,AT_SYMLINK_NOFOLLOW)||!S_ISDIR(st->st_mode)||st->st_dev!=parent.st_dev)return -1;
 *childfd=atb_checked_dir_open(bootfd,component,st);if(*childfd<0)return -1;
 size_t count=0;if(atb_tree_walk(*childfd,st->st_dev,0,&count,false)){close(*childfd);*childfd=-1;return -1;}
 return 0;
}
/* Return 0 success, -1 refused/no change, -2 failed rollback (stock fallback),
 * 1 permanent erase incomplete AFTER configs committed. Never restore a boot
 * entry to a potentially partially erased mod. Keep exact backup only if rollback fails. */
static int atb_remove_entry(struct menu*m,int index,int erase,const char*root,const char*config,const char*runtime){
 if(!root||!config||!runtime||index<0||index>=m->count||m->row[index].mode==STAY_STOCK||m->count<2)return -1;
 char base[PATH_MAX],boot[PATH_MAX],canon[PATH_MAX];
 if(!realpath(root,base)||strcmp(root,base))return -1;
 int z=snprintf(boot,sizeof boot,"%s/sampleboot",base);
 if(z<0||z>=PATH_MAX||!atb_dir(boot))return -1;
 z=snprintf(canon,sizeof canon,"%s/selector.cfg",boot);
 if(z<0||z>=PATH_MAX||strcmp(config,canon)||!strcmp(runtime,config)||!atb_regular(config)||!atb_regular(runtime))return -1;
 struct menu current,ram;
 if(load_menu(config,&current)||load_menu(runtime,&ram)||!atb_same_menu(m,&current)||!atb_same_menu(m,&ram))return -1;
 char raw[ATB_CONFIG_LIMIT],data[ATB_CONFIG_LIMIT];size_t len=0,out=0;
 if(atb_read_config(config,raw,&len)<0)return -1;
 int row=0;
 for(size_t start=0;start<len;){
  char*newline=memchr(raw+start,'\n',len-start);if(!newline)return -1;
  size_t end=(size_t)(newline-raw)+1,n=end-start;
  bool entry=raw[start]!='#'&&raw[start]!='\n'&&!(n==2&&raw[start]=='\r');
  bool remove=entry&&row==index;if(entry)row++;
  if(!remove){memcpy(data+out,raw+start,n);out+=n;}
  start=end;
 }
 if(row!=m->count)return -1;
 char prep[PATH_MAX]={0},rprep[PATH_MAX]={0},backup[PATH_MAX]={0},runleaf[PATH_MAX];
 char folder[PATH_MAX]={0},component[MENU_PATH_MAX+1]={0};
 int result=-1,committed=0,bootfd=-1,runfd=-1,childfd=-1;struct menu next,newram;struct stat folder_st;
 bootfd=open(boot,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 if(bootfd<0)return -1;
 runfd=atb_open_parent(runtime,runleaf);
 if(runfd<0||!atb_regular_at(bootfd,"selector.cfg")||!atb_regular_at(runfd,runleaf))goto done;
 if(erase){
  if(atb_dedicated_folder(m,index,base,bootfd,folder,component)<0){fprintf(stderr,"ATB erase refused: non-dedicated target\n");goto done;}
  if(atb_preflight_tree(bootfd,component,&childfd,&folder_st)){fprintf(stderr,"ATB erase preflight refused errno=%d\n",errno);goto done;}
 }
 if(atb_temp_at(bootfd,".atb-config-next",prep,data,out)||atb_temp_at(runfd,".atb-config-next",rprep,data,out)||atb_temp_at(bootfd,".atb-config-backup",backup,raw,len))goto done;
 if(load_menu_at(bootfd,prep,&next)||load_menu_at(runfd,rprep,&newram)||!atb_same_menu(&next,&newram)||next.count!=m->count-1||next.stock<0)goto done;
 if(!atb_fresh_config_at(bootfd,"selector.cfg",m,raw,len)||load_menu_at(runfd,runleaf,&ram)||!atb_same_menu(m,&ram))goto done;
 if(erase){
  struct stat now;size_t count=0;
  if(fstatat(bootfd,component,&now,AT_SYMLINK_NOFOLLOW)||!atb_same_inode(&folder_st,&now)||atb_tree_walk(childfd,folder_st.st_dev,0,&count,false)){fprintf(stderr,"ATB erase changed before commit\n");goto done;}
 }
 /* The card directory entry for the exact backup must be durable before
    changing the canonical config. Its replacement must be durable before
    permanently unlinking mod files. Unsupported/failed sync refuses erase. */
 if(fsync(bootfd)){fprintf(stderr,"ATB backup directory sync failed errno=%d\n",errno);goto done;}
 if(renameat(bootfd,prep,bootfd,"selector.cfg"))goto done;
 prep[0]=0;committed=1;
 if(fsync(bootfd)){fprintf(stderr,"ATB canonical directory sync failed errno=%d\n",errno);goto done;}
 if(renameat(runfd,rprep,runfd,runleaf))goto done;
 rprep[0]=0;*m=next;result=0;
 /* Both configs now exclude this entry. No irreversible operation prior to this.
    A later erase failure leaves config removed to prevent booting partial files. */
 if(erase){
  size_t count=0;struct stat now;
  if(fstatat(bootfd,component,&now,AT_SYMLINK_NOFOLLOW)||!atb_same_inode(&folder_st,&now)||
     atb_tree_walk(childfd,folder_st.st_dev,0,&count,true)||
     atb_unlink_checked(bootfd,component,&folder_st,AT_REMOVEDIR)){
   fprintf(stderr,"ATB permanent erase incomplete errno=%d entries=%zu; menu entry removed\n",errno,count);result=1;
  }else if(fsync(bootfd)){fprintf(stderr,"ATB erase directory sync incomplete errno=%d\n",errno);result=1;}
  else fprintf(stderr,"ATB permanent erase complete entries=%zu\n",count);
 }
done:
 if(result<0&&committed){
  /* The exact fsynced backup already exists; replacing a directory entry
   * needs no new file allocation, unlike writing another rollback temp. */
  if(!backup[0]||renameat(bootfd,backup,bootfd,"selector.cfg"))result=-2;
  else{backup[0]=0;if(fsync(bootfd))result=-2;}
  if(result==-2)fprintf(stderr,"ATB configuration rollback failed\n");
 }
 if(prep[0])unlinkat(bootfd,prep,0);
 if(rprep[0]&&runfd>=0)unlinkat(runfd,rprep,0);
 /* Retain the backup only if rollback failed and it still exists; ordinary
  * refusals/commits must not accumulate backup files. */
 if(backup[0]&&result!=-2){
  if(unlinkat(bootfd,backup,0)||fsync(bootfd))fprintf(stderr,"ATB config backup cleanup incomplete errno=%d\n",errno);
 }
 if(childfd>=0)close(childfd);if(runfd>=0)close(runfd);if(bootfd>=0)close(bootfd);
 return result;
}
#endif
