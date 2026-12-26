/* All visible counts 1..32. */
#include "menu.h"
#include "mpc_midi.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 static const int pads[]={37,36,42,82,40,38,46,44};
 for(int fixed=0;fixed<=1;fixed++)for(int n=1;n<=32;n++){
  struct menu m={.count=n,.stock=n-1};int pages=atb_page_count(&m,fixed);
  int sum=0,maximum=atb_page_size(&m,fixed,0),min=atb_page_size(&m,fixed,pages-1);
  assert(maximum-min<=1&&maximum<=atb_page_rows(fixed)&&min>=1);
  for(int p=0;p<pages;p++){
   int start=atb_page_start(&m,fixed,p),size=atb_page_size(&m,fixed,p);
   assert(start==sum);sum+=size;
   for(int local=0;local<size;local++){
    int c=start+local;assert(atb_page_for_cursor(&m,fixed,c)==p);
    for(int k=0;k<8;k++)assert(atb_page_event(ATB_PAD_ON,pads[k],127,&m,&c,fixed)==(k<size?start+k+1:0));
    int next=(p+1)%pages,next_start=atb_page_start(&m,fixed,next),next_size=atb_page_size(&m,fixed,next);
    int expected=next_start+(local<next_size?local:next_size-1);
    assert(!atb_page_event(ATB_BUTTON_ON,ATB_PAD_BANK,127,&m,&c,fixed)&&c==expected);
    c=start+local;assert(!atb_page_event(ATB_BUTTON_ON,ATB_PLUS,127,&m,&c,fixed)&&c==expected);
    int prev=(p+pages-1)%pages,prev_size=atb_page_size(&m,fixed,prev);
    c=start+local;assert(!atb_page_event(ATB_BUTTON_ON,ATB_MINUS,127,&m,&c,fixed)&&c==atb_page_start(&m,fixed,prev)+(local<prev_size?local:prev_size-1));
   }
  }
  assert(sum==n);
 }
 puts("Balanced pages 64 layouts (1..32 both modes), absolute mapping, page-local pads, +/- and PAD BANK wrapping and cursor clamp PASS");
}
