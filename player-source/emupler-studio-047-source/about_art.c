/* SPDX-License-Identifier: GPL-3.0-or-later */
#define main deck_art_main
#include "art.c"
#undef main
#include <stdint.h>
#include "native/pixel.h"
#include "native/version.h"
static void label(int x,int y,int size,int ink,const char *t){
 for(;*t;t++,x+=6*size){
  int i=*t>='A'&&*t<='Z'?*t-'A':*t>='0'&&*t<='9'?26+*t-'0':-1;
  for(int j=0;j<7;j++)for(int k=0;k<5;k++)
   if(i>=0?(glyphs[i][j]&(16>>k)):((*t=='.'&&j==6&&k==2)||(*t=='_'&&j==6)))
    cairo_rectangle(c,x+k*size,y+j*size,size,size);
 }
 fill(ink);
}
int main(void){
 FILE *out=fopen("about.bin","wb");
 for(int f=0;f<8;f++){
  cairo_surface_t *surf=cairo_image_surface_create(CAIRO_FORMAT_RGB24,320,240);
  c=cairo_create(surf);cairo_set_line_cap(c,CAIRO_LINE_CAP_ROUND);
  int mint=0x70edce,white=0xfff3d9,navy=0x10152d;
  color(navy);cairo_paint(c);
  cairo_save(c);cairo_translate(c,20,5);bird(f);cairo_restore(c);
  label(16,132,2,white,"EMUPLER");
  label(16,153,1,mint,"STUDIO AND PLAYER");
  label(166,34,2,white,"ABOUT");
  label(166,61,2,mint,"0.2.0");
  label(166,101,1,white,"OSCILLUNE");
  label(166,117,1,mint,"");
  line(14,174,306,174,1,0x435376);
  label(16,180,1,mint,"OSCILLUNE 2026   APP GPL 3.0 OR LATER");
  label(16,190,1,white,"NO WARRANTY  SEE LICENSE");
  label(16,201,1,white,"FFMPEG 7.1  COPYRIGHT THE FFMPEG DEVELOPERS");
  label(16,212,1,white,"LGPL 2.1 OR LATER  THIRD_PARTY_LICENSES");
  label(16,227,1,mint,"STOP  BACK");
  cairo_surface_flush(surf);unsigned char *data=cairo_image_surface_get_data(surf);
  if(!f){fwrite(data,4,320*240,out);cairo_surface_write_to_png(surf,"design.png");}
  else for(int y=5;y<121;y++)fwrite(data+4*(y*320+20),4,120,out);
  cairo_destroy(c);cairo_surface_destroy(surf);
 }
 return fclose(out);
}
