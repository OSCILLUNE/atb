/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ATB_MUSIC_H
#define ATB_MUSIC_H
enum { MUSIC_OFF, MUSIC_STARTING, MUSIC_PLAYING, MUSIC_ERROR };
int atb_music_state(void);
void atb_music_volume(unsigned value);
void atb_music_start(const char*path);
void atb_music_stop(void);
#endif
