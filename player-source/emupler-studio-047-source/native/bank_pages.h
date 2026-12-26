/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_BANK_PAGES_H
#define EMUPLER_BANK_PAGES_H
#include <stdio.h>
enum { GAMES_PER_PAGE=6 };
static inline int bank_next_cursor(int cursor,int count){
    int next=(cursor/GAMES_PER_PAGE+1)*GAMES_PER_PAGE;
    return next<count?next:0;
}
static inline char bank_page_letter(int page){
    return page>=0&&page<26?(char)('A'+page):0;
}
static inline void bank_page_label(char *out,size_t cap,int page){
    if(page<0){if(cap)out[0]='\0';return;}
    if(page<26)snprintf(out,cap,"%c",bank_page_letter(page));
    else snprintf(out,cap,"P%d",page+1);
}
static inline unsigned bank_page_lamps(int page){
    enum {A=1,B=2,C=4,D=8,E=16,F=32,G=64,H=128};
    static const unsigned char code[]={
      A,B,C,D,E,F,G,H,
      A|E, A|B|F, A|C|E|F|G|H, A|B|E, A|C|E|F|G|H, A|C|F|H,
      A|B|C|D|E|F|G|H, C|D|E|F|G|H,
      B|E|F, A|C|D|E|F|G|H,
      A|B|D|E|G|H, B|E|F|G, A|B|C|E|G, B|E|G,
      A|D|E|G|H, A|D|F|G, A|B|C|F|H, A|C|D|E|F|H
    };
    return page>=0&&page<26?code[page]:0;
}
#endif
