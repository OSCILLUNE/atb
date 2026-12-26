/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SAMPLETERM_HW_H
#define SAMPLETERM_HW_H
#include <stdint.h>
/* XRGB8888 pixels; stride is measured in pixels. */
extern uint32_t *hw_fb;
extern int hw_stride;
extern int hw_screen_failed;
extern int hw_screen_retry_pending;
int hw_screen_open(void); /* 0 on success; -1 with errno on failure */
void hw_screen_flush(int x0, int y0, int x1, int y1); /* exclusive ends */
void hw_screen_close(void);
void hw_midi_close(int fd);
void hw_install_stop_signals(void (*handler)(int));
#endif
