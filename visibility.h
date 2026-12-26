/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_VISIBILITY_H
#define ATB_VISIBILITY_H
/* Persistent exact canonical row identities; never edits selector.cfg or mod files. */
#include "remove_mod.h"
struct atb_hidden {bool rows[MENU_MAX];};
static int atb_identity(const struct row*r,char*out,size_t size){
 const char*mode=r->mode==STOP_STOCK?"stop-stock":r->mode==START_STOCK?"start-stock":"stock";
 int n=snprintf(out,size,"%s|%s|%s\n",r->label,r->path,mode);
 return n>0&&(size_t)n<size?n:-1;
}
static bool atb_hidden_path(const char*root,char path[PATH_MAX]){
 char base[PATH_MAX],boot[PATH_MAX];
 if(!root||!realpath(root,base)||strcmp(root,base))return false;
 int n=snprintf(boot,sizeof boot,"%s/sampleboot",base);
 if(n<0||n>=PATH_MAX||!atb_dir(boot))return false;
 n=snprintf(path,PATH_MAX,"%s/atb-hidden.cfg",boot);
 return n>0&&n<PATH_MAX;
}
static int atb_hidden_load(const char*path,const struct menu*m,struct atb_hidden*out){
 memset(out,0,sizeof *out);if(!path||!*path)return -1;
 struct stat st;if(lstat(path,&st)<0)return errno==ENOENT?0:-1;
 if(!S_ISREG(st.st_mode)||S_ISLNK(st.st_mode))return -1;
 char raw[ATB_CONFIG_LIMIT];size_t n=0;
 if(atb_read_config(path,raw,&n)||n<6||memcmp(raw,"ATBH1\n",6))return -1;
 struct atb_hidden temp={0};
 for(size_t start=6;start<n;){
  char*nl=memchr(raw+start,'\n',n-start);if(!nl)return -1;
  size_t end=(size_t)(nl-raw)+1,len=end-start;
  if(len>301||len<4||memchr(raw+start,'|',len)==NULL)return -1;
  char entry[302];memcpy(entry,raw+start,len-1);entry[len-1]=0;
  char*path_part=strchr(entry,'|');if(!path_part)return -1;*path_part++=0;
  char*mode=strchr(path_part,'|');if(!mode)return -1;*mode++=0;
  if(!atb_safe_label(entry)||!atb_safe_path(path_part)||(strcmp(mode,"start-stock")&&strcmp(mode,"stop-stock")))return -1;
  for(int i=0;i<m->count;i++)if(i!=m->stock){
   char exact[302];int k=atb_identity(&m->row[i],exact,sizeof exact);
   if(k>0&&(size_t)k==len&&!memcmp(exact,raw+start,len))temp.rows[i]=true;
  }
  start=end;
 }
 *out=temp;return 0;
}
static int atb_hidden_save(const char*path,const struct menu*m,const struct atb_hidden*h){
 if(!path||!*path)return -1;
 struct stat st;if(lstat(path,&st)==0){if(!S_ISREG(st.st_mode)||S_ISLNK(st.st_mode))return -1;}
 else if(errno!=ENOENT)return -1;
 char text[ATB_CONFIG_LIMIT]="ATBH1\n";size_t len=6;
 for(int i=0;i<m->count;i++)if(i!=m->stock&&h->rows[i]){
  int n=atb_identity(&m->row[i],text+len,sizeof text-len);if(n<0)return -1;len+=(size_t)n;
 }
 return atb_atomic_save(path,text,len);
}
static void atb_visibility_view(const struct menu*m,const struct atb_hidden*h,bool show,struct menu*view,int map[MENU_MAX],bool markers[MENU_MAX]){
 *view=(struct menu){.stock=-1};memset(markers,0,MENU_MAX*sizeof *markers);
 for(int i=0;i<m->count;i++){
  bool hidden=i!=m->stock&&h->rows[i];if(hidden&&!show)continue;
  int v=view->count++;view->row[v]=m->row[i];map[v]=i;markers[v]=hidden;
  if(i==m->stock)view->stock=v;
 }
}
static int atb_view_cursor(const struct menu*view,const int map[MENU_MAX],int previous,int fallback){
 for(int i=0;i<view->count;i++)if(map[i]==previous)return i;
 return fallback<view->count?fallback:view->count-1;
}
#endif
