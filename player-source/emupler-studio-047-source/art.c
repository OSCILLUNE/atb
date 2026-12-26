/* SPDX-License-Identifier: GPL-3.0-or-later */
// Offline vector originals for the 320x240 display. No Cairo on the target.
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include "native/theme_palette.h"
static cairo_t *c;
static void color(int a){cairo_set_source_rgb(c,(a>>16)/255.,((a>>8)&255)/255.,(a&255)/255.);}
#define M(x,y) cairo_move_to(c,x,y)
#define L(x,y) cairo_line_to(c,x,y)
#define C(...) cairo_curve_to(c,__VA_ARGS__)
static void fill(int a){color(a);cairo_fill(c);}
static void pen(double w,int a){color(a);cairo_set_line_width(c,w);cairo_stroke(c);}
static void dot(double x,double y,double r,int a){cairo_arc(c,x,y,r,0,6.28319);fill(a);}
static void line(double x,double y,double u,double v,double w,int a){M(x,y);L(u,v);pen(w,a);}
static void stop(cairo_pattern_t *p,double t,int a,double alpha){cairo_pattern_add_color_stop_rgba(p,t,(a>>16)/255.,((a>>8)&255)/255.,(a&255)/255.,alpha);}
static void wash(cairo_pattern_t*p){cairo_set_source(c,p);cairo_paint(c);cairo_pattern_destroy(p);}
static void arc(double x,double y,double r,double a,double b,double w,int col){cairo_arc(c,x,y,r,a,b);pen(w,col);}
static void friend(int x,int y,int col,int flip){
 cairo_save(c);cairo_translate(c,x,y);cairo_scale(c,flip,1);
 dot(-9,14,6,0x331933);dot(10,14,6,0x331933);
 M(0,-14);C(-3,-25,-14,-21,-14,-23);C(-15,-16,-6,-15,0,-14);fill(0xc0d66b);
 dot(0,0,17,0x472546);dot(0,-2,16,col);
 arc(0,-1,13,3.8,4.4,2,0xffddb4);
 for(int i=-1;i<=1;i+=2){dot(3+i*6,-2,3,0x301c3c);dot(4+i*6,-3,1,0xfff6cd);line(2+i*10,3,4+i*10,3,2,0xf39291);}
 arc(3,2,3,.4,2.7,1.3,0x372039);cairo_restore(c);
}
static void scene(int n){
 Skin s=themes[n];
 cairo_pattern_t *p=cairo_pattern_create_linear(0,52,0,213);
 stop(p,0,s.bg,1);stop(p,.64,s.block,1);stop(p,1,s.bg,1);wash(p);
 if(n==0){ // outrun
  dot(42,171,22,0xc55888);
  for(int y=161;y<192;y+=5)line(15,y,67,y,2,0x43305c);
  for(int i=0;i<320;i+=4){int h=3+((i*73)%17);line(i,185,i,185-h,4,0x191b42);}
  line(0,185,320,185,1,0x7d67bc);
  for(int i=-10;i<=10;i++)line(160+i*13,185,160+i*39,216,.7,0x58559a);
  for(int i=0;i<5;i++)line(0,186+i*i*2,320,186+i*i*2,.7,0x58559a);
 }else if(n==1){
  for(int i=-30;i<350;i+=14)line(i,210,i+65,146,8,(i%3)?0x543228:0xa4462d);
  for(int i=0;i<320;i+=5)line(i,184,i,184+sin(i*.28)*14,2,0xc59961);
 }else if(n==2||n==4){
  for(int a=0;a<2;a++){
   int x=a?279:41;
   if(n==2){
    for(int r=8;r<=32;r+=8)arc(x,180,r,0,6.29,.7,0x775129);
    for(int j=0;j<12;j++)line(x,180,x+32*cos(j*.524),180+32*sin(j*.524),.6,0x775129);
    line(x,180,x+20,159,2,0xd18c33);dot(x-12,189,2,0xffcb71);
   }else{
    for(int i=-40;i<40;i++){M(x+i,182+11*sin(i*.16)+4*sin(i*.41));L(x+i+1,182+11*sin((i+1)*.16)+4*sin((i+1)*.41));pen(2,0x53ad75);}
    for(int i=0;i<240;i+=3)line(x-42,i,x+42,i,.8,0x11362b);
   }
  }
 }else if(n==3){
  dot(282,170,22,0xe37548);
  for(int j=0;j<3;j++){M(0,220);for(int i=0;i<=320;i+=3)L(i,171+j*14+sin(.095*i+j)*7+cos(.18*i)*3);L(320,220);fill((int[]){0x852f35,0x521d2c,0x250f20}[j]);}
  for(int x=17;x<320;x+=286){line(x,211,x+5,168,4,0x25101e);for(int i=-2;i<=2;i++){M(x+5,169);C(x+8*i,156,x+14*i,160,x+17*i,176);C(x+13*i,168,x+10*i,167,x+5,169);fill(0x25101e);}}
 }else if(n==5){
  int co[]={0xc7516a,0xd48145,0xdabc63,0x59ac8d,0x4089b7,0x8761ba};
  for(int i=0;i<6;i++){M(-10,157+i*8);C(85,158+i*8,140,242+i*8,332,58+i*12);pen(8.5,co[i]);}
 }else if(n==6||n==11){
  for(int j=0;j<2;j++)for(int x=0;x<=320;x+=16)dot(x,204+j*11+6*sin(x*.08),17,j?0x453260:0x735582);
  if(n==11){friend(37,184,0xda8978,1);friend(283,184,0x65bca7,-1);}
  else for(int i=0;i<15;i++){int x=i*23,y=166+i*13%36,r=5+i%4*3;dot(x,y,r,0x966caf);arc(x,y,r-1,3.5,5,1.5,0xffdcf6);arc(x,y,r-2,.3,1.6,1,0x81cfe1);}
 }else if(n==8){
  for(int j=0;j<2;j++)for(int k=0;k<8;k++){
    int x=j?282:38;
    arc(x,182,5+k*4,0,6.29,k==4?2:.75,k==4?0x858585:0x474747);
    dot(x,182,3,0xbbbbbb);
  }
 }else if(n==7){
  for(int i=0;i<19;i++){M(-4,138+5*i);C(64,230-i*3,245,80+9*i,330,197-i*3);pen(1,n==7?0x345580:0x484848);}
  if(n==7){dot(280,176,15,0x98bcdc);dot(274,171,15,0x142849);}
 }else if(n==9){
  for(int j=0;j<4;j++){M(-6,157+14*j);C(70,133+22*j,195,237,327,138+j*17);L(327,230);L(-6,230);fill((int[]){0x44877c,0x2d6965,0x1e494b,0x122d36}[j]);}
 }else if(n==10){
  for(int j=0;j<3;j++){M(-20,200);C(68,115,48,215,145,201);C(222,181,289,218,341,130);pen((int[]){30,25,1}[j],(int[]){0x829e41,0x202929,0xb7bd84}[j]);}
  for(int j=0;j<2;j++){
    cairo_save(c);cairo_translate(c,j?278:35,j?183:168);cairo_rotate(c,j?-.55:.14);
    for(int k=-1;k<=1;k+=2){line(-6,k*5,-4,k*5,3,0x111515);line(4,k*5,6,k*5,3,0x111515);}
    line(-6,0,6,0,9,j?0xed6946:0xffe270);line(2,-3,2,3,3,0x263336);line(-4,-2,-4,2,2,0x263336);
    cairo_restore(c);
  }
 }else{
  for(int x=39;x<=281;x+=242){
   dot(x,182,29,0x100f10);arc(x,182,28,0,6.29,1.5,0xa46c48);
   for(int i=0;i<=24;i++){double a=2.5+.185*i,r=i%3?22:18;line(x+r*cos(a),182+r*sin(a),x+24*cos(a),182+24*sin(a),i%3?1:2,i>19?0xe45132:0xe9bb83);}
   double a=x<100?3.9:5.5;line(x,182,x+19*cos(a),182+19*sin(a),2,0xff6026);dot(x,182,4,0xb59a70);line(x-7,195,x+7,195,3,0x6e4b33);
  }
 }
 p=cairo_pattern_create_linear(0,0,320,0);
 stop(p,0,s.bg,.19);stop(p,.18,s.bg,.16);stop(p,.31,s.bg,.88);stop(p,.69,s.bg,.88);stop(p,.82,s.bg,.16);stop(p,1,s.bg,.19);wash(p);
}
static void bird(int f){
 int blue=0x202043,cream=0xffecc4,coral=0xf46059;
 cairo_translate(c,60,58);cairo_scale(c,.92,.92);
 dot(0,0,52,0x283155);arc(0,0,52,3.8,5.9,2,0x6ddbd2);
 cairo_save(c);cairo_arc(c,0,0,52,0,6.29);cairo_clip(c);
 cairo_translate(c,0,3*sin(f*.7854));
 M(-32,60);C(-3,24,-47,0,-12,-29);C(10,-47,35,-22,27,3);C(18,21,0,14,18,60);fill(0x75cdc8);
 M(-23,56);C(-6,35,-15,2,-1,-18);C(8,-30,29,-27,28,-5);C(31,15,3,7,18,57);fill(cream);
 M(-18,-16);C(-19,-38,-34,-35,-42,-37);L(-28,-26);L(-41,-22);L(-16,-12);fill(0x75cdc8);
 M(-13,-25);L(-25,-47);L(-8,-36);L(-9,-54);L(10,-33);fill(0x75cdc8);
 /* Headband arches from the near earcup over the crown of the head (perspective), not onto the forehead. */
 M(-24,-8);C(-29,-28,-13,-38,2,-35);pen(6,blue);
 M(-23,-8);C(-27,-26,-13,-36,1,-34);pen(2.2,coral);
 /* Front crest tuft tucks the far end of the headband neatly behind the feathers. */
 M(-4,-32);L(-1,-42);L(9,-29);fill(0x75cdc8);
 M(20,0);C(26,-8,44,-4,49,6);L(21,8);fill(0xffaf3f);
 M(21,8);L(45,7);L(25,14);fill(0xe06536);
 dot(32,1,1.3,blue);
 if(f==6)line(7,-7,18,-7,3,blue);else{dot(13,-8,6,blue);dot(15,-10,2,0xffffff);}
 dot(-21,2,18,blue);dot(-21,2,14,coral);dot(-21,2,10,0xa53456);
 for(int j=-1;j<2;j++){int h=3+2*cos(f*1.57+j);line(-21+j*4,2-h,-21+j*4,2+h,2,cream);}
 M(-14,28);C(-3,35,10,34,18,29);L(21,39);C(12,46,-7,44,-16,39);fill(coral);
 cairo_restore(c);
}
int main(void){
 FILE *out=fopen("art.bin","wb");
 for(int n=0;n<21;n++){
  int w=n<13?320:120,h=n<13?240:116;
  cairo_surface_t *surf=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);
  c=cairo_create(surf);cairo_set_line_cap(c,CAIRO_LINE_CAP_ROUND);
  if(n<13)scene(n);else bird(n-13);
  cairo_surface_flush(surf);
  fwrite(cairo_image_surface_get_data(surf)+(n<13?53*w*4:0),4,w*(n<13?160:h),out);
  cairo_destroy(c);cairo_surface_destroy(surf);
 }
 return fclose(out);
}
