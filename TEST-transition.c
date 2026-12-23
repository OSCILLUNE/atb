/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "transition.h"
int main(void){
 struct transition p={0};
 assert(!atb_transition_ready(&p,1234));
 assert(atb_transition_arm(&p,4,1234));
 assert(atb_transition_wait(&p,1234)==800);
 assert(!atb_transition_arm(&p,2,1270)); /* no new selection or delay */
 assert(!atb_transition_cancel(&p,0x89,0x52,0));
 assert(!atb_transition_cancel(&p,0x99,0x51,127));
 assert(!atb_transition_cancel(&p,0x90,0x51,0));
 assert(atb_transition_wait(&p,2033)==1);
 assert(!atb_transition_ready(&p,2033));
 assert(atb_transition_ready(&p,2034)==4);
 assert(atb_transition_cancel(&p,0x90,0x51,127)); /* input wins on deadline */
 assert(!atb_transition_ready(&p,2034));
 assert(!atb_transition_ready(&p,5000));
 assert(atb_transition_arm(&p,1,59999)); /* genuine choice before idle timeout */
 assert(atb_transition_ready(&p,60799)==1);
 assert(atb_transition_cancel(&p,0x90,0x51,127));
 assert(!atb_transition_wait(&p,60800));
 return 0;
}
