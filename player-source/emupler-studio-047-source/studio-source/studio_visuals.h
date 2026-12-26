/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_STUDIO_VISUALS_H
#define EMUPLER_STUDIO_VISUALS_H
#include <math.h>
#include <stdint.h>

static void studio_draw_visualizer(int x0,int y0,int w,int h,const int16_t (*samples)[2],unsigned nsamples,
                                   unsigned bands,unsigned view_mode,const Skin *s,
                                   void (*box)(int,int,int,int,uint32_t),
                                   void (*line_fn)(int,int,int,int,uint32_t)){
 box(x0,y0,w,h,s->block);
 for(int i=1;i<6;i++)box(x0+i*(w/6),y0+3,1,h-7,s->bg);
 for(int i=1;i<4;i++)box(x0+3,y0+2+i*((h-5)/4),w-7,1,s->bg);
 int mid_x=x0+w/2, mid_y=y0+h/2;
 if(view_mode==0){
    int amp=(h-13)/2;
    int px=x0+6, py=mid_y;
    for(unsigned i=0;i<nsamples;i++){
      int x=x0+6+(int)(i*(unsigned)(w-12)/(nsamples>1?nsamples-1:1));
      int y=mid_y-((int)samples[i][0]+samples[i][1])*amp/65536;
      if(i)line_fn(px,py,x,y,s->accent);
      px=x;py=y;
    }
 }else if(view_mode==1){
    int max_h=h-15;
    int step=(w-12)/(int)bands;if(step<4)step=4;
    int bar_w=step>4?step-4:step-1;
    for(unsigned j=0;j<bands;j++){
      unsigned bin=1+(j*j*61)/((bands-1)*(bands-1));
      const double coeff=2*cos(6.283185307179586*bin/(double)nsamples);
      double v1=0,v2=0;
      for(unsigned i=0;i<nsamples;i++){
        double gain=i<nsamples/2?i/(nsamples/2.0):(nsamples-1-i)/(nsamples/2.0);
        double v=(samples[i][0]+samples[i][1])*(gain/65536.0)+coeff*v1-v2;v2=v1;v1=v;
      }
      double power=v1*v1+v2*v2-coeff*v1*v2;
      int bh=(int)(log1p(power>0?power:0)*(max_h/7.4));if(bh>max_h)bh=max_h;if(bh<0)bh=0;
      box(x0+6+step*(int)j,y0+h-7-bh,bar_w,bh+1,j%2?s->alt:s->accent);
    }
 }else{
    box(mid_x,y0+4,1,h-10,s->muted);
    box(x0+9,mid_y,w-18,1,s->muted);
    int rx=(w-16)/4, ry=(h-14)/2;
    for(unsigned i=0;i<nsamples;i++){
      int x=mid_x+samples[i][0]*rx/32768;
      int y=mid_y-samples[i][1]*ry/32768;
      box(x,y,2,2,s->accent);
    }
 }
}

#endif
