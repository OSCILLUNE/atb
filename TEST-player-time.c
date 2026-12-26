#include "player-source/emupler-studio-047-source/studio-source/player_time.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>
int main(void){
 assert(player_pcm_position(INT64_C(45000000))==INT64_C(2160000000));
 assert(player_pcm_position(PLAYER_MAX_DURATION_MS)==INT64_C(29030400000));
 assert(player_pcm_position(INT64_MAX)==INT64_C(29030400000));
 assert(player_pcm_position(-1)==0);
 assert(player_seek_position(PLAYER_MAX_DURATION_MS,127)==PLAYER_MAX_DURATION_MS-1);
 assert(player_seek_position(PLAYER_MAX_DURATION_MS,0)==0);
 assert(player_seek_position(INT64_MAX,127)==0&&!player_duration_valid(INT64_MAX));
 assert(player_seek_position(60000,64)>30000&&player_seek_position(60000,64)<31000);
 puts("64-bit timeline/PCM positions beyond legacy 12.4h overflow, 7-day bound, malformed huge duration and seek endpoints PASS");
}
