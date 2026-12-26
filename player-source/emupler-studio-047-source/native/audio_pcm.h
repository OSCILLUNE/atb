/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_AUDIO_PCM_H
#define EMUPLER_AUDIO_PCM_H
#include <stddef.h>
#include <stdint.h>
int emu_audio_open(double input_rate);
int emu_audio_open_buffered(double input_rate, unsigned prefill_ms);
unsigned emu_audio_channels(void);
int emu_audio_route_available(void);
int emu_audio_restore_route(void);
size_t emu_audio_batch(const int16_t *samples, size_t frames);
void emu_audio_sample(int16_t left, int16_t right);
void emu_audio_flush(void);
void emu_audio_close(void);
void emu_audio_limit_lead(void);
void emu_audio_diag_start(const char *path, const char *system);
void emu_audio_diag_step(int64_t now_ms, int active);
void emu_audio_route_tick(int64_t now);
void emu_audio_set_volume(unsigned value);
void emu_audio_seed_volume(unsigned value); /* Before submitting first PCM. */
#endif
