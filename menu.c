/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#endif
#include "menu.h"
#include "mpc_midi.h"
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <strings.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdlib.h>

int atb_safe_label(const char *s){
 if(!s||!*s||strlen(s)>24)return 0;
 bool readable=false;
 for(;*s;s++){
  if(!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -",*s))return 0;
  if(*s!=' '&&*s!='-')readable=true;
 }
 return readable;
}
int atb_safe_path(const char *p){
 if(!p)return 0;
 size_t len=strlen(p);if(!len||len>MENU_PATH_MAX||*p=='/'||p[len-1]=='/')return 0;
 for(const char *s=p;*s;){
  const char *q=strchr(s,'/');size_t n=q?(size_t)(q-s):strlen(s);
  if(!n||s[n-1]=='.')return 0;
  for(size_t i=0;i<n;i++)if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-",s[i]))return 0;
  if(!q)break;
  s=q+1;
 }
 return 1;
}
static int load_menu_fd(int fd,struct menu *m){
 *m=(struct menu){.stock=-1};
 if(fd<0)return -1;
 struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>=64*1024){close(fd);return -1;}
 FILE*f=fdopen(fd,"r");if(!f){close(fd);return -1;}
 char line[512];int bad=0;size_t total=0;
 while(fgets(line,sizeof line,f)){
  size_t n=strlen(line);total+=n;if(!n||line[n-1]!='\n'||total>=64*1024){bad=1;break;}
  line[--n]=0;if(n&&line[n-1]=='\r')line[--n]=0;
  if(!n||line[0]=='#')continue;
  char *p=strchr(line,'|');if(!p||m->count==MENU_MAX){bad=1;break;}
  *p++=0;char *v=strchr(p,'|');if(!v){bad=1;break;}
  *v++=0;if(!atb_safe_label(line)){bad=1;break;}
  enum mode md;
  if(!strcmp(v,"stock")&&!strcmp(p,"-")&&m->stock<0){md=STAY_STOCK;m->stock=m->count;}
  else if(atb_safe_path(p)&&!strcmp(v,"start-stock"))md=START_STOCK;
  else if(atb_safe_path(p)&&!strcmp(v,"stop-stock"))md=STOP_STOCK;
  else {bad=1;break;}
  for(int i=0;i<m->count;i++)if(!strcmp(m->row[i].label,line)||!strcasecmp(m->row[i].path,p)){bad=1;break;}
  if(bad)break;
  struct row *r=&m->row[m->count++];strcpy(r->label,line);strcpy(r->path,p);r->mode=md;
 }
 if(ferror(f))bad=1;
 fclose(f);return bad||m->stock<0||m->count<1?-1:0;
}
int load_menu(const char *path,struct menu*m){return load_menu_fd(open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC),m);}
int load_menu_at(int parent,const char*leaf,struct menu*m){return load_menu_fd(openat(parent,leaf,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC),m);}
static int checked_row(const struct menu *m,int index,const char *root,char buf[PATH_MAX]){
 if(index<0||index>=m->count)return -1;
 const struct row *r=&m->row[index];
 if(r->mode==STAY_STOCK){buf[0]=0;return 0;}
 char base[PATH_MAX];if(!realpath(root,base)||!atb_safe_path(r->path))return -1;
 int n=snprintf(buf,PATH_MAX,"%s/%s",base,r->path);
 if(n<0||n>=PATH_MAX)return -1;
 for(char *p=buf+strlen(base)+1;;p++){
  if(*p=='/'||!*p){
   char c=*p;*p=0;struct stat st;
   if(lstat(buf,&st)<0||S_ISLNK(st.st_mode)||(c&&!S_ISDIR(st.st_mode))||(!c&&!S_ISREG(st.st_mode)))return -1;
   if(!c)break;
   *p=c;
  }
 }
 return 0;
}
int atb_target_available(const struct menu*m,int index,const char*root){char buf[PATH_MAX];return checked_row(m,index,root,buf)==0;}
int resolve_row(const struct menu*m,int index,const char*root){
 char buf[PATH_MAX];if(checked_row(m,index,root,buf)<0)return -1;
 if(m->row[index].mode==STAY_STOCK){puts("stock|");return 0;}
 printf("%s|%s\n",m->row[index].mode==START_STOCK?"start-stock":"stop-stock",buf);return 0;
}
int midi_event(int st,int a,int b,const struct menu*m,int *cursor){
 if(st==ATB_CONTROL_CHANGE&&a==ATB_DATA_CC&&b){*cursor=(*cursor+m->count+(b<=64?1:-1))%m->count;return 0;}
 if(!b)return 0;
 if(st==ATB_BUTTON_ON){
  if(a==ATB_DATA_PRESS)return *cursor+1; /* STOP/PLAY handled as music controls by selector loop */
 }
 if(st==ATB_PAD_ON){
  int row=atb_pad_index(a);
  if(row>=0&&row<m->count)return row+1;
 }
 return 0;
}

int atb_page_rows(int fixed){return fixed?ATB_FIXED_ROWS:ATB_AUTO_ROWS;}
int atb_page_count(const struct menu*m,int fixed){int n=atb_page_rows(fixed);return (m->count+n-1)/n;}
int atb_page_start(const struct menu*m,int fixed,int page){
 int pages=atb_page_count(m,fixed);if(!pages||page<0||page>=pages)return -1;
 int q=m->count/pages,r=m->count%pages;
 return page*q+(page<r?page:r);
}
int atb_page_size(const struct menu*m,int fixed,int page){
 int pages=atb_page_count(m,fixed);if(!pages||page<0||page>=pages)return 0;
 return m->count/pages+(page<m->count%pages?1:0);
}
int atb_page_for_cursor(const struct menu*m,int fixed,int cursor){
 int pages=atb_page_count(m,fixed);
 if(!pages||cursor<0||cursor>=m->count)return -1;
 for(int page=0;page<pages;page++)if(cursor<atb_page_start(m,fixed,page)+atb_page_size(m,fixed,page))return page;
 return -1;
}
int atb_nested(const struct row*r){
 int n=0;if(r->mode==STAY_STOCK)return 0;
 for(const char*p=r->path;*p;p++)if(*p=='/')n++;
 return n>2;
}
int atb_page_event(int st,int a,int b,const struct menu*m,int *cursor,int fixed){
 if(!b||m->count<1)return 0;
 int page=atb_page_for_cursor(m,fixed,*cursor);if(page<0)return 0;
 int first=atb_page_start(m,fixed,page),shown=atb_page_size(m,fixed,page);
 if(st==ATB_CONTROL_CHANGE&&a==ATB_DATA_CC){
  *cursor=(*cursor+m->count+(b<=64?1:-1))%m->count;return 0;
 }
 if(st==ATB_BUTTON_ON&&(a==ATB_MINUS||a==ATB_PLUS||a==ATB_PAD_BANK)){
  int pages=atb_page_count(m,fixed),local=*cursor-first;
  page=(page+pages+(a==ATB_MINUS?-1:1))%pages;
  int size=atb_page_size(m,fixed,page);
  *cursor=atb_page_start(m,fixed,page)+(local<size?local:size-1);return 0;
 }
 if(st==ATB_BUTTON_ON&&a==ATB_DATA_PRESS)return *cursor+1;
 if(st==ATB_PAD_ON){
  int row=atb_pad_index(a);if(row>=0&&row<shown)return first+row+1;
 }
 return 0;
}
