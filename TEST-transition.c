/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "transition.h"
int main(void){
 struct transition p={0};
 assert(!atb_transition_ready(&p,1234));
 assert(atb_transition_arm(&p,4,1234));
 assert(atb_transition_wait(&p,1234)==800);
 assert(!atb_transition_arm(&p,2,1270)); /* no new selection or delay */
 assert(atb_transition_wait(&p,2033)==1);
 assert(!atb_transition_ready(&p,2033));
 assert(atb_transition_ready(&p,2034)==4);
 /* STOP now manages song only; selected boot remains armed. */
 assert(atb_transition_ready(&p,5000)==4);
 return 0;
}
