/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "menu.h"
#include "mpc_midi.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdlib.h>

static int safe_label(const char *s){
 if(!*s||strlen(s)>24)return 0;
 for(;*s;s++)if(!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -",*s))return 0;
 return 1;
}
static int safe_path(const char *p){
 size_t len=strlen(p);if(!len||len>MENU_PATH_MAX||*p=='/'||p[len-1]=='/')return 0;
 for(const char *s=p;*s;){
  const char *q=strchr(s,'/');size_t n=q?(size_t)(q-s):strlen(s);
  if(!n||(n==1&&s[0]=='.')||(n==2&&s[0]=='.'&&s[1]=='.'))return 0;
  for(size_t i=0;i<n;i++)if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-",s[i]))return 0;
  if(!q)break;
  s=q+1;
 }
 return 1;
}
int load_menu(const char *path,struct menu *m){
 *m=(struct menu){.stock=-1};FILE*f=fopen(path,"r");if(!f)return -1;
 char line[512];int bad=0;
 while(fgets(line,sizeof line,f)){
  size_t n=strlen(line);if(!n||line[n-1]!='\n'){bad=1;break;}
  line[--n]=0;if(n&&line[n-1]=='\r')line[--n]=0;
  if(!n||line[0]=='#')continue;
  char *p=strchr(line,'|');if(!p||m->count==MENU_MAX){bad=1;break;}
  *p++=0;char *v=strchr(p,'|');if(!v){bad=1;break;}
  *v++=0;if(!safe_label(line)){bad=1;break;}
  enum mode md;
  if(!strcmp(v,"stock")&&!strcmp(p,"-")&&m->stock<0){md=STAY_STOCK;m->stock=m->count;}
  else if(safe_path(p)&&!strcmp(v,"start-stock"))md=START_STOCK;
  else if(safe_path(p)&&!strcmp(v,"stop-stock"))md=STOP_STOCK;
  else {bad=1;break;}
  for(int i=0;i<m->count;i++)if(!strcmp(m->row[i].label,line)||!strcmp(m->row[i].path,p)){bad=1;break;}
  if(bad)break;
  struct row *r=&m->row[m->count++];strcpy(r->label,line);strcpy(r->path,p);r->mode=md;
 }
 if(ferror(f))bad=1;
 fclose(f);return bad||m->stock<0||m->count<1?-1:0;
}
int resolve_row(const struct menu *m,int index,const char *root){
 if(index<0||index>=m->count)return -1;
 const struct row *r=&m->row[index];
 if(r->mode==STAY_STOCK){puts("stock|");return 0;}
 char buf[PATH_MAX],base[PATH_MAX];if(!realpath(root,base)||!safe_path(r->path))return -1;
 int n=snprintf(buf,sizeof buf,"%s/%s",base,r->path);
 if(n<0||(size_t)n>=sizeof buf)return -1;
 for(char *p=buf+strlen(base)+1;;p++){
  if(*p=='/'||!*p){
   char c=*p;*p=0;struct stat st;
   if(lstat(buf,&st)<0||S_ISLNK(st.st_mode)||(c&&!S_ISDIR(st.st_mode))||(!c&&!S_ISREG(st.st_mode)))return -1;
   if(!c)break;
   *p=c;
  }
 }
 printf("%s|%s\n",r->mode==START_STOCK?"start-stock":"stop-stock",buf);return 0;
}
int midi_event(int st,int a,int b,const struct menu*m,int *cursor){
 if(st==ATB_CONTROL_CHANGE&&a==ATB_DATA_CC&&b){*cursor=(*cursor+m->count+(b<=64?1:-1))%m->count;return 0;}
 if(!b)return 0;
 if(st==ATB_BUTTON_ON){
  if(a==ATB_STOP)return m->stock+1;
  if(a==ATB_DATA_PRESS||a==ATB_PLAY)return *cursor+1;
 }
 if(st==ATB_PAD_ON){
  int row=atb_pad_index(a);
  if(row>=0&&row<m->count)return row+1;
 }
 return 0;
}
